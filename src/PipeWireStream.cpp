#include "PipeWireStream.h"
#include <QDebug>
#include <spa/param/video/format-utils.h>
#include <spa/debug/types.h>
#include <spa/param/video/type-info.h>
#include <cstring>

const struct pw_stream_events PipeWireStream::streamEvents = {
    .version = PW_VERSION_STREAM_EVENTS,
    .state_changed = onStreamStateChanged,
    .param_changed = onStreamParamChanged,
    .process = onStreamProcess,
};

PipeWireStream::PipeWireStream(QObject *parent)
    : QObject(parent)
    , m_loop(nullptr)
    , m_context(nullptr)
    , m_core(nullptr)
    , m_stream(nullptr)
    , m_videoInfoValid(false)
    , m_isRunning(false)
{
    pw_init(nullptr, nullptr);
}

PipeWireStream::~PipeWireStream()
{
    stop();
    pw_deinit();
}

bool PipeWireStream::start(int fd, uint nodeId)
{
    if (m_isRunning) {
        return true;
    }

    m_loop = pw_thread_loop_new("magnifier", nullptr);
    if (!m_loop) {
        emit error("Failed to create PipeWire loop");
        return false;
    }

    m_context = pw_context_new(pw_thread_loop_get_loop(m_loop), nullptr, 0);
    if (!m_context) {
        emit error("Failed to create PipeWire context");
        pw_thread_loop_destroy(m_loop);
        m_loop = nullptr;
        return false;
    }

    m_core = pw_context_connect_fd(m_context, fd, nullptr, 0);
    if (!m_core) {
        emit error("Failed to connect to PipeWire");
        pw_context_destroy(m_context);
        pw_thread_loop_destroy(m_loop);
        m_context = nullptr;
        m_loop = nullptr;
        return false;
    }

    struct pw_properties *props = pw_properties_new(
        PW_KEY_MEDIA_TYPE, "Video",
        PW_KEY_MEDIA_CATEGORY, "Capture",
        PW_KEY_MEDIA_ROLE, "Screen",
        nullptr
    );

    m_stream = pw_stream_new(m_core, "magnifier-capture", props);
    if (!m_stream) {
        emit error("Failed to create PipeWire stream");
        pw_core_disconnect(m_core);
        pw_context_destroy(m_context);
        pw_thread_loop_destroy(m_loop);
        m_core = nullptr;
        m_context = nullptr;
        m_loop = nullptr;
        return false;
    }

    spa_zero(m_streamListener);
    pw_stream_add_listener(m_stream, &m_streamListener, &streamEvents, this);

    // Build format params - request BGRx format for easy Qt conversion
    uint8_t buffer[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));

    // Pre-create structures to avoid rvalue issues
    struct spa_rectangle defSize = SPA_RECTANGLE(1920, 1080);
    struct spa_rectangle minSize = SPA_RECTANGLE(1, 1);
    struct spa_rectangle maxSize = SPA_RECTANGLE(4096, 4096);
    struct spa_fraction defRate = SPA_FRACTION(30, 1);
    struct spa_fraction minRate = SPA_FRACTION(0, 1);
    struct spa_fraction maxRate = SPA_FRACTION(60, 1);

    const struct spa_pod *params[1];
    params[0] = static_cast<const struct spa_pod*>(spa_pod_builder_add_object(&builder,
        SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat,
        SPA_FORMAT_mediaType, SPA_POD_Id(SPA_MEDIA_TYPE_video),
        SPA_FORMAT_mediaSubtype, SPA_POD_Id(SPA_MEDIA_SUBTYPE_raw),
        SPA_FORMAT_VIDEO_format, SPA_POD_CHOICE_ENUM_Id(4,
            SPA_VIDEO_FORMAT_BGRx,
            SPA_VIDEO_FORMAT_BGRx,
            SPA_VIDEO_FORMAT_RGBx,
            SPA_VIDEO_FORMAT_RGBA),
        SPA_FORMAT_VIDEO_size, SPA_POD_CHOICE_RANGE_Rectangle(&defSize, &minSize, &maxSize),
        SPA_FORMAT_VIDEO_framerate, SPA_POD_CHOICE_RANGE_Fraction(&defRate, &minRate, &maxRate)));

    pw_thread_loop_lock(m_loop);

    int res = pw_stream_connect(m_stream,
        PW_DIRECTION_INPUT,
        nodeId,
        static_cast<enum pw_stream_flags>(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS),
        params, 1);

    if (res < 0) {
        pw_thread_loop_unlock(m_loop);
        emit error(QString("Stream connect failed: %1").arg(strerror(-res)));
        return false;
    }

    pw_thread_loop_unlock(m_loop);
    pw_thread_loop_start(m_loop);

    m_isRunning = true;
    return true;
}

void PipeWireStream::stop()
{
    if (!m_isRunning) {
        return;
    }

    m_isRunning = false;

    if (m_loop) {
        pw_thread_loop_stop(m_loop);
    }

    if (m_stream) {
        pw_stream_destroy(m_stream);
        m_stream = nullptr;
    }

    if (m_core) {
        pw_core_disconnect(m_core);
        m_core = nullptr;
    }

    if (m_context) {
        pw_context_destroy(m_context);
        m_context = nullptr;
    }

    if (m_loop) {
        pw_thread_loop_destroy(m_loop);
        m_loop = nullptr;
    }
}

QImage PipeWireStream::currentFrame()
{
    QMutexLocker locker(&m_frameMutex);
    return m_currentFrame.copy();
}

void PipeWireStream::onStreamStateChanged(void *data, enum pw_stream_state old,
                                          enum pw_stream_state state, const char *error)
{
    Q_UNUSED(old);
    Q_UNUSED(data);
    qDebug() << "Stream state:" << pw_stream_state_as_string(state);

    if (error) {
        qDebug() << "Stream error:" << error;
    }
}

void PipeWireStream::onStreamParamChanged(void *data, uint32_t id, const struct spa_pod *param)
{
    PipeWireStream *self = static_cast<PipeWireStream*>(data);

    if (!param || id != SPA_PARAM_Format) {
        return;
    }

    if (spa_format_video_raw_parse(param, &self->m_videoInfo) < 0) {
        return;
    }

    self->m_videoInfoValid = true;
    qDebug() << "Video format:" << self->m_videoInfo.size.width << "x" << self->m_videoInfo.size.height
             << "format:" << self->m_videoInfo.format;

    // Configure buffers
    uint8_t buffer[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));

    const struct spa_pod *params[1];
    params[0] = static_cast<const struct spa_pod*>(spa_pod_builder_add_object(&builder,
        SPA_TYPE_OBJECT_ParamBuffers, SPA_PARAM_Buffers,
        SPA_PARAM_BUFFERS_buffers, SPA_POD_CHOICE_RANGE_Int(8, 2, 16),
        SPA_PARAM_BUFFERS_dataType, SPA_POD_CHOICE_FLAGS_Int(1 << SPA_DATA_MemPtr)));

    pw_stream_update_params(self->m_stream, params, 1);
}

void PipeWireStream::onStreamProcess(void *data)
{
    PipeWireStream *self = static_cast<PipeWireStream*>(data);
    self->processFrame();
}

void PipeWireStream::processFrame()
{
    if (!m_videoInfoValid) {
        return;
    }

    struct pw_buffer *pwBuffer = pw_stream_dequeue_buffer(m_stream);
    if (!pwBuffer) {
        return;
    }

    struct spa_buffer *spaBuffer = pwBuffer->buffer;
    if (!spaBuffer->datas[0].data) {
        pw_stream_queue_buffer(m_stream, pwBuffer);
        return;
    }

    int width = m_videoInfo.size.width;
    int height = m_videoInfo.size.height;
    int stride = spaBuffer->datas[0].chunk->stride;
    void *frameData = spaBuffer->datas[0].data;

    QImage::Format format = QImage::Format_Invalid;
    switch (m_videoInfo.format) {
        case SPA_VIDEO_FORMAT_BGRx:
        case SPA_VIDEO_FORMAT_BGRA:
            format = QImage::Format_RGB32;
            break;
        case SPA_VIDEO_FORMAT_RGBx:
        case SPA_VIDEO_FORMAT_RGBA:
            format = QImage::Format_RGBX8888;
            break;
        default:
            qDebug() << "Unsupported format:" << m_videoInfo.format;
            pw_stream_queue_buffer(m_stream, pwBuffer);
            return;
    }

    QImage frame(static_cast<uchar*>(frameData), width, height, stride, format);

    {
        QMutexLocker locker(&m_frameMutex);
        m_currentFrame = frame.copy();
    }

    pw_stream_queue_buffer(m_stream, pwBuffer);

    QMetaObject::invokeMethod(this, "frameReady", Qt::QueuedConnection);
}
