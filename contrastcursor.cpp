// SPDX-License-Identifier: GPL-2.0-or-later

#include <kwin/compositor.h>
#include <kwin/core/backendoutput.h>
#include <kwin/core/outputlayer.h>
#include <kwin/core/renderbackend.h>
#include <kwin/core/rendertarget.h>
#include <kwin/core/renderviewport.h>
#include <kwin/cursor.h>
#include <kwin/cursorsource.h>
#include <kwin/effect/effect.h>
#include <kwin/effect/effecthandler.h>
#include <kwin/main.h>
#include <kwin/opengl/glshader.h>
#include <kwin/opengl/glshadermanager.h>
#include <kwin/opengl/gltexture.h>
#include <kwin/scene/scene.h>
#include <kwin/scene/workspacescene.h>

#include <QPainter>
#include <QTimer>

#include <algorithm>
#include <optional>
#include <unordered_map>

namespace KWin
{

class ContrastCursor : public Effect
{
public:
    ContrastCursor()
    {
        auto *cursors = Cursors::self();
        m_viewRemoved = connect(kwinApp()->scene(), &Scene::viewRemoved, this, [this](RenderView *view) {
            // Removing the exclusion view also emits viewRemoved. Extract its owner first.
            auto removedView = m_cursorViews.extract(view);
        });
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
        clearOutputView();
        disconnect(m_viewRemoved);
        repaintDisplays(m_geometry.toAlignedRect());
    }

    bool isActive() const override
    {
        return !m_image.isNull() && !Cursors::self()->isCursorHidden() && !effects->isScreenLocked();
    }

    bool blocksDirectScanout() const override
    {
        return m_outputView != nullptr;
    }

    int requestedEffectChainPosition() const override
    {
        // Draw after effects that transform or recolor the scene.
        return -100;
    }

    void prePaintScreen(ScreenPrePaintData &data) override
    {
        effects->prePaintScreen(data);

        auto *view = qobject_cast<SceneView *>(data.view);
        if (!view || !view->backendOutput() || !m_geometry.intersects(view->viewport())) {
            return;
        }

        // Erase any inversion left in a reused compositing buffer when plane selection changes.
        data.paint |= m_geometry.toAlignedRect();
        if (canScanOutScene(view)) {
            return;
        }

        auto [cursorView, inserted] = m_cursorViews.try_emplace(view);
        if (inserted) {
            cursorView->second = std::make_unique<ItemTreeView>(
                view, kwinApp()->scene()->cursorItem(), view->logicalOutput(), nullptr, nullptr);
        }
        m_outputView = view;
        m_cursorView = cursorView->second.get();
        // Suppress the native cursor only in this display pass. Capture views still use
        // KWin's own cursor and respect the capture application's cursor setting.
        view->addExclusiveView(m_cursorView);
    }

    void postPaintScreen() override
    {
        clearOutputView();
        effects->postPaintScreen();
    }

    bool paintScreen(const RenderTarget &target, const RenderViewport &viewport,
                     int mask, const Region &damage, LogicalOutput *screen) override
    {
        if (!effects->paintScreen(target, viewport, mask, damage, screen)) {
            return false;
        }

        if (!m_outputView || !target.framebuffer() || !m_geometry.intersects(viewport.renderRect())) {
            return true;
        }

        const Rect deviceBounds = viewport.mapToDeviceCoordinatesAligned(m_geometry);
        const Region affected = damage & deviceBounds & target.transformedRect();
        if (affected.isEmpty()) {
            return true;
        }
        const Region clip = viewport.transform().map(affected, target.transformedSize());

        if (!m_texture) {
            m_texture = GLTexture::upload(m_image);
            if (!m_texture) {
                return true;
            }
            m_texture->setFilter(GL_LINEAR);
            m_texture->setWrapMode(GL_CLAMP_TO_EDGE);
        }

        const Rect bounds = m_geometry.scaled(viewport.scale()).rounded();
        QMatrix4x4 matrix = viewport.projectionMatrix();
        matrix.translate(bounds.x(), bounds.y());
        auto *shaders = ShaderManager::instance();
        auto *shader = shaders->pushShader(ShaderTrait::MapTexture);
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

    void clearOutputView()
    {
        if (m_outputView) {
            m_outputView->removeExclusiveView(m_cursorView);
            m_cursorView = nullptr;
            m_outputView = nullptr;
        }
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
            m_image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            QPainter painter(&m_image);
            painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
            painter.fillRect(QRectF(QPointF{}, m_image.deviceIndependentSize()), Qt::white);
            painter.end();
            effects->makeOpenGLContextCurrent();
            m_texture.reset();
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

    QTimer m_refresh;
    QImage m_image;
    qint64 m_sourceKey = 0;
    QPointF m_hotspot;
    RectF m_geometry;
    std::unique_ptr<GLTexture> m_texture;
    SceneView *m_outputView = nullptr;
    ItemTreeView *m_cursorView = nullptr;
    std::unordered_map<RenderView *, std::unique_ptr<ItemTreeView>> m_cursorViews;
    QMetaObject::Connection m_viewRemoved;
};

KWIN_EFFECT_FACTORY_SUPPORTED(ContrastCursor, "metadata.json",
                              return effects && effects->waylandDisplay() && effects->isOpenGLCompositing();)

}

#include "contrastcursor.moc"
