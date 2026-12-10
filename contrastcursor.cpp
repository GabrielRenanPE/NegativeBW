// SPDX-License-Identifier: GPL-2.0-or-later

#include "contrastcursorconfig.h"

#include <kwin/compositor.h>
#include <kwin/core/backendoutput.h>
#include <kwin/core/outputlayer.h>
#include <kwin/core/renderbackend.h>
#include <kwin/core/renderdevice.h>
#include <kwin/core/rendertarget.h>
#include <kwin/core/renderviewport.h>
#include <kwin/cursor.h>
#include <kwin/cursorsource.h>
#include <kwin/effect/effect.h>
#include <kwin/effect/effecthandler.h>
#include <kwin/main.h>
#include <kwin/opengl/eglcontext.h>
#include <kwin/opengl/glshader.h>
#include <kwin/opengl/glshadermanager.h>
#include <kwin/opengl/gltexture.h>
#include <kwin/scene/imageitem.h>
#include <kwin/scene/item.h>
#include <kwin/scene/scene.h>
#include <kwin/scene/workspacescene.h>

#include <QPainter>
#include <QPointer>
#include <QScopeGuard>
#include <QTimer>

#include <algorithm>
#include <optional>

namespace KWin
{

// A paint-only exclusion that borrows the real display layer. It does not
// register as a scene view, schedule repaints, or participate in presentation.
class CursorPaintFilter final : public RenderView
{
public:
    CursorPaintFilter(SceneView *view, Item *cursor)
        : RenderView(view->logicalOutput(), view->backendOutput(), view->layer(), view->renderDevice())
        , m_view(view)
        , m_cursor(cursor)
    {
    }

    bool shouldRenderItem(Item *item) const override
    {
        return m_cursor && (item == m_cursor || m_cursor->isAncestorOf(item));
    }

    RectF viewport() const override { return m_view->viewport(); }
    qreal scale() const override { return m_view->scale(); }
    SurfaceItem *scanoutCandidate() const override { return nullptr; }
    Region collectDamage() override { return {}; }
    void paint(const RenderTarget &, const QPoint &, const Region &) override {}
    double desiredHdrHeadroom() const override { return m_view->desiredHdrHeadroom(); }
    std::chrono::nanoseconds nextPresentationTimestamp() const override { return m_view->nextPresentationTimestamp(); }
    uint refreshRate() const override { return m_view->refreshRate(); }

private:
    SceneView *const m_view;
    const QPointer<Item> m_cursor;
};

class ContrastCursor : public Effect
{
public:
    ContrastCursor()
        : m_config(kwinApp()->config())
    {
        reconfigure(ReconfigureAll);
        auto *cursors = Cursors::self();
        m_refresh.setSingleShot(true);
        connect(&m_refresh, &QTimer::timeout, this, &ContrastCursor::refreshImage);
        connect(cursors, &Cursors::currentCursorChanged, this, [this] { m_refresh.start(0); });
        connect(cursors, &Cursors::hiddenChanged, this, [this] { m_refresh.start(0); });
        connect(cursors, &Cursors::positionChanged, this, [this](Cursor *cursor, const QPointF &) {
            if (cursor == Cursors::self()->currentCursor()) {
                updateGeometry();
            }
        });
        connect(effects, &EffectsHandler::screenLockingChanged, this, [this](bool) {
            m_refresh.start(0);
        });
        m_refresh.start(0);
    }

    ~ContrastCursor() override
    {
        repaintDisplays(activeCursor().geometry.toAlignedRect());
    }

    bool isActive() const override
    {
        return !activeCursor().geometry.isEmpty();
    }

    void reconfigure(ReconfigureFlags) override
    {
        m_config.load();
        repaintDisplays(activeCursor().geometry.toAlignedRect());
    }

    bool blocksDirectScanout() const override
    {
        return !m_outputPasses.isEmpty() && m_outputPasses.back().view;
    }

    int requestedEffectChainPosition() const override
    {
        // Draw after effects that transform or recolor the scene.
        return -100;
    }

    void prePaintScreen(ScreenPrePaintData &data) override
    {
        // Each pre/post pair selects a display pass independently. Captures
        // and scanout candidates leave the slot empty.
        m_outputPasses.emplaceBack();
        effects->prePaintScreen(data);

        auto *view = qobject_cast<SceneView *>(data.view);
        if (!view || !view->backendOutput() || !view->layer()) {
            return;
        }
        const auto cursor = activeCursor();
        if (!cursor.geometry.intersects(view->viewport())) {
            return;
        }

        // Erase any inversion left in a reused compositing buffer when plane selection changes.
        data.paint |= cursor.geometry.toAlignedRect();
        if (!m_config.alwaysInvert() && canScanOutScene(view)) {
            return;
        }

        m_outputPasses.back() = {view, cursor};
    }

    void postPaintScreen() override
    {
        m_outputPasses.removeLast();
        effects->postPaintScreen();
    }

    bool paintScreen(const RenderTarget &target, const RenderViewport &viewport,
                     int mask, const Region &damage, LogicalOutput *screen) override
    {
        const auto pass = m_outputPasses.isEmpty() ? OutputPass{} : m_outputPasses.back();
        const auto &view = pass.view;
        const auto &cursor = pass.cursor;
        if (!view || !view->layer() || view->logicalOutput() != screen || !target.framebuffer()
            || !cursor.item || !cursor.item->isVisible() || !cursor.geometry.intersects(viewport.renderRect())) {
            return effects->paintScreen(target, viewport, mask, damage, screen);
        }

        const Rect deviceBounds = viewport.mapToDeviceCoordinatesAligned(cursor.geometry);
        const Region affected = damage & deviceBounds & target.transformedRect();
        if (affected.isEmpty()) {
            return effects->paintScreen(target, viewport, mask, damage, screen);
        }
        const Region clip = viewport.transform().map(affected, target.transformedSize());

        auto *context = EglContext::currentContext();
        const auto primaryContext = Compositor::self()->primaryDevice()->eglContext();
        if (!context || !primaryContext || !primaryContext->isCompatibleWith(context)) {
            return effects->paintScreen(target, viewport, mask, damage, screen);
        }
        auto *shakeImage = qobject_cast<ImageItem *>(cursor.item.get());
        const QImage source = shakeImage ? shakeImage->image() : m_image;
        if (source.isNull()) {
            return effects->paintScreen(target, viewport, mask, damage, screen);
        }
        if (!m_texture || m_textureKey != source.cacheKey()) {
            m_texture = GLTexture::upload(shakeImage ? whiteMask(source) : source);
            if (!m_texture) {
                return effects->paintScreen(target, viewport, mask, damage, screen);
            }
            m_textureKey = source.cacheKey();
            m_texture->setFilter(GL_LINEAR);
            m_texture->setWrapMode(GL_CLAMP_TO_EDGE);
        }

        auto *shaders = ShaderManager::instance();
        auto *shader = shaders->shader(ShaderTrait::MapTexture);
        if (!shader) {
            return effects->paintScreen(target, viewport, mask, damage, screen);
        }

        {
            CursorPaintFilter filter(view, cursor.item);
            view->addExclusiveView(&filter);
            // Compositor::composite() sends Wayland presentation feedback
            // before postPaintScreen(). Remove the filter before paint returns.
            const auto removeFilter = qScopeGuard([&view, &filter] {
                if (view) {
                    view->removeExclusiveView(&filter);
                }
            });
            if (!effects->paintScreen(target, viewport, mask, damage, screen)) {
                return false;
            }
        }

        const Rect bounds = cursor.geometry.scaled(viewport.scale()).rounded();
        QMatrix4x4 matrix = viewport.projectionMatrix();
        matrix.translate(bounds.x(), bounds.y());
        shaders->pushShader(shader);
        shader->setUniform(GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);

        const bool blending = glIsEnabled(GL_BLEND);
        const bool scissoring = glIsEnabled(GL_SCISSOR_TEST);
        GLint scissor[4];
        GLint srcRgb, dstRgb, srcAlpha, dstAlpha, equationRgb, equationAlpha;
        glGetIntegerv(GL_SCISSOR_BOX, scissor);
        glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
        glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
        glGetIntegerv(GL_BLEND_EQUATION_RGB, &equationRgb);
        glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equationAlpha);

        glEnable(GL_SCISSOR_TEST);
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        // A premultiplied white mask yields alpha * (1 - background) + (1 - alpha) * background.
        glBlendFuncSeparate(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        m_texture->render(clip, bounds.size(), true);

        glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
        glBlendEquationSeparate(equationRgb, equationAlpha);
        glScissor(scissor[0], scissor[1], scissor[2], scissor[3]);
        if (!blending) {
            glDisable(GL_BLEND);
        }
        if (!scissoring) {
            glDisable(GL_SCISSOR_TEST);
        }
        shaders->popShader();
        return true;
    }

private:
    struct CursorPaintData
    {
        QPointer<Item> item;
        RectF geometry;
    };

    struct OutputPass
    {
        QPointer<SceneView> view;
        CursorPaintData cursor;
    };

    CursorPaintData activeCursor() const
    {
        if (effects->isScreenLocked()) {
            return {};
        }
        auto *scene = kwinApp()->scene();
        if (!Cursors::self()->isCursorHidden()) {
            return {scene->cursorItem(), m_geometry};
        }

        // Shake Cursor hides the standard pointer and puts a scaled image in the workspace overlay.
        // Identify its private item through Qt so other overlays and hidden cursors are untouched.
        for (auto *item : scene->overlayItem()->childItems()) {
            if (!item->isVisible() || !item->inherits("KWin::ShakeCursorItem")) {
                continue;
            }
            for (auto *child : item->childItems()) {
                if (auto *image = qobject_cast<ImageItem *>(child); image && image->isVisible() && !image->image().isNull()) {
                    return {image, image->mapToScene(image->rect())};
                }
            }
        }
        return {};
    }

    static QImage whiteMask(const QImage &image)
    {
        QImage mask = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QPainter painter(&mask);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(QRectF(QPointF{}, mask.deviceIndependentSize()), Qt::white);
        painter.end();
        return mask;
    }

    bool canScanOutScene(SceneView *view) const
    {
        auto *output = view->backendOutput();
        if (!output->scanoutDevice()) {
            return false;
        }

        static const auto overlayOverride = []() -> std::optional<bool> {
            bool valid = false;
            const int value = qEnvironmentVariableIntValue("KWIN_USE_OVERLAYS", &valid);
            if (valid) {
                return value == 1;
            }
            return std::nullopt;
        }();
        const bool overlaysAllowed = overlayOverride.value_or(output->recommendsOverlayUse());
        const auto layers = Compositor::self()->backend()->compatibleOutputLayers(output);
        const auto planeCount = std::ranges::count_if(layers, [overlaysAllowed](OutputLayer *layer) {
            return overlaysAllowed || layer->type() != OutputLayerType::GenericLayer;
        });

        // Use KWin's own layer selection while our scanout veto is still clear.
        // Including the scene container means the background still needs compositing.
        auto *scene = kwinApp()->scene();
        const auto candidates = scene->layerCandidates(planeCount);
        return !candidates.contains(scene->containerItem())
            && std::ranges::any_of(candidates, [scene](Item *item) {
                return item != scene->cursorItem();
            });
    }

    void refreshImage()
    {
        auto *cursors = Cursors::self();
        auto *cursor = cursors->currentCursor();
        if (!cursor || cursor->geometry().isEmpty() || cursors->isCursorHidden() || effects->isScreenLocked()) {
            m_image = QImage();
            m_sourceKey = 0;
            updateGeometry();
            return;
        }

        QImage image;
        QPointF hotspot;
        if (auto *shape = qobject_cast<ShapeCursorSource *>(cursor->source())) {
            image = shape->image();
            hotspot = shape->hotspot();
        } else {
            // Client-supplied cursor surfaces are captured by KWin's cursor renderer.
            const auto captured = effects->cursorImage();
            image = captured.image();
            hotspot = captured.hotSpot();
        }

        if (image.isNull()) {
            m_image = QImage();
            m_sourceKey = 0;
            updateGeometry();
            return;
        }

        if (m_sourceKey != image.cacheKey()) {
            m_sourceKey = image.cacheKey();
            m_image = whiteMask(image);
        }
        m_hotspot = hotspot;
        updateGeometry();
        repaintDisplays(m_geometry.toAlignedRect());
    }

    void repaintDisplays(const Rect &region)
    {
        if (region.isEmpty()) {
            return;
        }
        auto *scene = kwinApp()->scene();
        for (auto *view : scene->sceneViews()) {
            if (view->backendOutput()) {
                scene->addLogicalRepaint(view, region);
            }
        }
    }

    void updateGeometry()
    {
        const RectF next = m_image.isNull()
            ? RectF()
            : RectF(effects->cursorPos() - m_hotspot, m_image.deviceIndependentSize());
        if (m_geometry != next) {
            repaintDisplays(m_geometry.toAlignedRect());
            repaintDisplays(next.toAlignedRect());
            m_geometry = next;
        }
    }

    ContrastCursorConfig m_config;
    QTimer m_refresh;
    QImage m_image;
    qint64 m_sourceKey = 0;
    QPointF m_hotspot;
    RectF m_geometry;
    std::unique_ptr<GLTexture> m_texture;
    qint64 m_textureKey = 0;
    QList<OutputPass> m_outputPasses;
};

KWIN_EFFECT_FACTORY_SUPPORTED(ContrastCursor, "metadata.json",
                              return effects && effects->waylandDisplay() && effects->isOpenGLCompositing();)

}

#include "contrastcursor.moc"
