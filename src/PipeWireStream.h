#ifndef PIPEWIRESTREAM_H
#define PIPEWIRESTREAM_H

#include <QObject>
#include <QImage>
#include <QMutex>
#include <QThread>

#include <pipewire/pipewire.h>
#include <spa/param/video/format-utils.h>

class PipeWireStream : public QObject
{
    Q_OBJECT

public:
    explicit PipeWireStream(QObject *parent = nullptr);
    ~PipeWireStream();

    bool start(int fd, uint nodeId);
    void stop();
    QImage currentFrame();
    bool isRunning() const { return m_isRunning; }

signals:
    void frameReady();
    void error(const QString &message);

private:
    static void onStreamStateChanged(void *data, enum pw_stream_state old,
                                     enum pw_stream_state state, const char *error);
    static void onStreamParamChanged(void *data, uint32_t id, const struct spa_pod *param);
    static void onStreamProcess(void *data);

    void processFrame();

    struct pw_thread_loop *m_loop;
    struct pw_context *m_context;
    struct pw_core *m_core;
    struct pw_stream *m_stream;
    struct spa_hook m_streamListener;

    struct spa_video_info_raw m_videoInfo;
    bool m_videoInfoValid;

    QImage m_currentFrame;
    QMutex m_frameMutex;
    bool m_isRunning;

    static const struct pw_stream_events streamEvents;
};

#endif // PIPEWIRESTREAM_H
