// SPDX-License-Identifier: GPL-2.0-or-later

#include <kwin/core/rendertarget.h>
#include <kwin/core/renderviewport.h>
#include <kwin/cursor.h>
#include <kwin/cursorsource.h>
#include <kwin/effect/effect.h>
#include <kwin/effect/effecthandler.h>
#include <kwin/opengl/glshader.h>
#include <kwin/opengl/glshadermanager.h>
#include <kwin/opengl/gltexture.h>

#include <QPainter>
#include <QTimer>

namespace KWin
{

class ContrastCursor : public Effect
{
public:
    ContrastCursor()
    {
        auto *cursors = Cursors::self();
        m_refresh.setSingleShot(true);
        connect(&m_refresh, &QTimer::timeout, this, &ContrastCursor::refreshImage);
        connect(cursors, &Cursors::currentCursorChanged, this, [this] { m_refresh.start(0); });
        connect(cursors, &Cursors::hiddenChanged, this, [this] {
            if (!m_changingVisibility) {
                m_refresh.start(0);
            }
        });
        connect(cursors, &Cursors::positionChanged, this, [this](Cursor *cursor, const QPointF &) {
            if (cursor == Cursors::self()->currentCursor()) {
                updateGeometry();
                if (!m_replacesCursor) {
                    m_refresh.start(0);
                }
            }
        });
        connect(effects, &EffectsHandler::screenLockingChanged, this, [this](bool) {
            m_refresh.start(0);
        });
        m_refresh.start(0);
    }

    ~ContrastCursor() override
    {
        if (m_replacesCursor) {
            effects->showCursor();
        }
        effects->addRepaint(m_geometry.toAlignedRect());
    }

    bool isActive() const override
    {
        return m_replacesCursor;
    }

    bool blocksDirectScanout() const override
    {
        return m_replacesCursor;
    }

    int requestedEffectChainPosition() const override
    {
        // Draw after effects that transform or recolor the scene.
        return -100;
    }

    bool paintScreen(const RenderTarget &target, const RenderViewport &viewport,
                     int mask, const Region &damage, LogicalOutput *screen) override
    {
        if (!effects->paintScreen(target, viewport, mask, damage, screen)) {
            return false;
        }

        if (!target.framebuffer() || !m_geometry.intersects(viewport.renderRect())) {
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
    void refreshImage()
    {
        auto *cursors = Cursors::self();
        auto *cursor = cursors->currentCursor();
        if (!cursor || cursor->geometry().isEmpty() || effects->isScreenLocked()) {
            updateReplacement(false);
            return;
        }

        QImage image;
        QPointF hotspot;
        if (auto *shape = qobject_cast<ShapeCursorSource *>(cursor->source())) {
            image = shape->image();
            hotspot = shape->hotspot();
        } else {
            // Client-supplied cursor surfaces are captured by KWin's cursor renderer.
            // Restore visibility while capturing so that the cursor's children are paintable.
            updateReplacement(false);
            if (cursors->isCursorHidden()) {
                return;
            }
            const auto captured = effects->cursorImage();
            image = captured.image();
            hotspot = captured.hotSpot();
        }

        if (image.isNull() || (!m_replacesCursor && cursors->isCursorHidden())) {
            updateReplacement(false);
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
        updateReplacement(true);
        updateGeometry();
        effects->addRepaint(m_geometry.toAlignedRect());
    }

    void updateReplacement(bool replace)
    {
        if (replace == m_replacesCursor) {
            return;
        }
        m_replacesCursor = replace;
        // The timer coalesces source updates. Ignore the visibility change we caused.
        m_changingVisibility = true;
        if (replace) {
            effects->hideCursor();
        } else {
            effects->showCursor();
            updateGeometry();
        }
        m_changingVisibility = false;
    }

    void updateGeometry()
    {
        const RectF next = m_replacesCursor
            ? RectF(effects->cursorPos() - m_hotspot, m_image.deviceIndependentSize())
            : RectF();
        if (m_geometry != next) {
            effects->addRepaint(m_geometry.toAlignedRect());
            effects->addRepaint(next.toAlignedRect());
            m_geometry = next;
        }
    }

    QTimer m_refresh;
    QImage m_image;
    qint64 m_sourceKey = 0;
    QPointF m_hotspot;
    RectF m_geometry;
    std::unique_ptr<GLTexture> m_texture;
    bool m_replacesCursor = false;
    bool m_changingVisibility = false;
};

KWIN_EFFECT_FACTORY_SUPPORTED(ContrastCursor, "metadata.json",
                              return effects && effects->waylandDisplay() && effects->isOpenGLCompositing();)

}

#include "contrastcursor.moc"
