#include "backend/mpv/MpvVideoItem.hpp"
#include "backend/mpv/MpvBackend.hpp"

#include <mpv/render.h>
#include <mpv/render_gl.h>

#include <QGuiApplication>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QPointer>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <qguiapplication_platform.h>

namespace jellyfinqt::backend::mpv {

namespace {

void *getMpvGlProcAddress(void *, const char *name)
{
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    if (!ctx) {
        return nullptr;
    }
    return reinterpret_cast<void *>(ctx->getProcAddress(QByteArray(name)));
}

void onMpvRenderUpdate(void *ctx)
{
    auto *backend = static_cast<MpvBackend *>(ctx);
    QMetaObject::invokeMethod(backend, &MpvBackend::requestRenderUpdate, Qt::QueuedConnection);
}

class MpvVideoRenderer final : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvVideoRenderer(MpvBackend *backend)
        : m_backend(backend)
    {
    }

    ~MpvVideoRenderer() override
    {
        if (m_renderCtx) {
            mpv_render_context_set_update_callback(m_renderCtx, nullptr, nullptr);
            mpv_render_context_free(m_renderCtx);
            m_renderCtx = nullptr;
        }
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        if (!m_renderCtx) {
            initRenderContext();
        }
        QOpenGLFramebufferObjectFormat fmt;
        return new QOpenGLFramebufferObject(size, fmt);
    }

    void render() override
    {
        if (!m_renderCtx || !framebufferObject()) {
            return;
        }

        mpv_render_context_update(m_renderCtx);

        mpv_opengl_fbo fbo{};
        fbo.fbo = static_cast<int>(framebufferObject()->handle());
        fbo.w = framebufferObject()->width();
        fbo.h = framebufferObject()->height();
        fbo.internal_format = 0;

        int flipY = 0; // Matches Qt Quick's top-down FBO sampling with mirrorVertically = false.
        int block = 0; // Never stall the Qt Quick render loop (e.g., 180Hz OSD).

        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flipY},
            {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };

        mpv_render_context_render(m_renderCtx, params);
        mpv_render_context_report_swap(m_renderCtx);
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    void initRenderContext()
    {
        if (!m_backend || !m_backend->mpvHandle()) {
            return;
        }

        mpv_opengl_init_params glInit{&getMpvGlProcAddress, nullptr};

        QVector<mpv_render_param> params;
        params.push_back({MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)});
        params.push_back({MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit});

        // Required on Wayland for zero-copy VA-API EGL surface interop.
        if (auto *waylandApp = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
            if (void *wlDisplay = waylandApp->display()) {
                params.push_back({MPV_RENDER_PARAM_WL_DISPLAY, wlDisplay});
            }
        }

        params.push_back({MPV_RENDER_PARAM_INVALID, nullptr});

        if (mpv_render_context_create(&m_renderCtx, m_backend->mpvHandle(), params.data()) >= 0 && m_renderCtx) {
            mpv_render_context_set_update_callback(m_renderCtx, &onMpvRenderUpdate, m_backend.data());
        }
    }

    QPointer<MpvBackend> m_backend;
    mpv_render_context *m_renderCtx = nullptr;
};

} // namespace

MpvBackend *MpvVideoItem::s_backend = nullptr;

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
{
    setTextureFollowsItemSize(true);
    if (s_backend) {
        connect(s_backend, &MpvBackend::renderUpdateRequested,
                this, &MpvVideoItem::onMpvUpdate);
    }
}

void MpvVideoItem::setBackend(MpvBackend *backend)
{
    s_backend = backend;
}

MpvBackend *MpvVideoItem::backend()
{
    return s_backend;
}

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const
{
    return new MpvVideoRenderer(s_backend);
}

void MpvVideoItem::onMpvUpdate()
{
    update();
}

} // namespace jellyfinqt::backend::mpv
