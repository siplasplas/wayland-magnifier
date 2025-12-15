#ifndef SCREENCASTPORTAL_H
#define SCREENCASTPORTAL_H

#include <QObject>
#include <QDBusInterface>
#include <QDBusUnixFileDescriptor>

class ScreenCastPortal : public QObject
{
    Q_OBJECT

public:
    explicit ScreenCastPortal(QObject *parent = nullptr);
    ~ScreenCastPortal();

    void start();
    void stop();

    int pipewireFd() const { return m_pipewireFd; }
    uint pipewireNode() const { return m_pipewireNode; }
    bool isActive() const { return m_isActive; }

signals:
    void streamReady(int fd, uint nodeId);
    void error(const QString &message);

private slots:
    void onCreateSessionResponse(uint response, const QVariantMap &results);
    void onSelectSourcesResponse(uint response, const QVariantMap &results);
    void onStartResponse(uint response, const QVariantMap &results);

private:
    void createSession();
    void selectSources();
    void startStream();
    QString generateRequestToken();

    QDBusInterface *m_portalInterface;
    QString m_sessionHandle;
    QString m_requestToken;
    int m_pipewireFd;
    uint m_pipewireNode;
    bool m_isActive;
    int m_tokenCounter;
};

#endif // SCREENCASTPORTAL_H
