#include "ScreenCastPortal.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusPendingCall>
#include <QDBusMetaType>
#include <QCoreApplication>
#include <QDebug>
#include <unistd.h>

ScreenCastPortal::ScreenCastPortal(QObject *parent)
    : QObject(parent)
    , m_portalInterface(nullptr)
    , m_pipewireFd(-1)
    , m_pipewireNode(0)
    , m_isActive(false)
    , m_tokenCounter(0)
{
    m_portalInterface = new QDBusInterface(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.ScreenCast",
        QDBusConnection::sessionBus(),
        this
    );
}

ScreenCastPortal::~ScreenCastPortal()
{
    stop();
}

QString ScreenCastPortal::generateRequestToken()
{
    return QString("magnifier%1").arg(++m_tokenCounter);
}

void ScreenCastPortal::start()
{
    if (m_isActive) {
        return;
    }
    createSession();
}

void ScreenCastPortal::stop()
{
    if (m_pipewireFd >= 0) {
        close(m_pipewireFd);
        m_pipewireFd = -1;
    }
    m_isActive = false;
    m_sessionHandle.clear();
}

void ScreenCastPortal::createSession()
{
    m_requestToken = generateRequestToken();

    // Get DBus sender name and convert to path format (":1.123" -> "1_123")
    QString senderName = QDBusConnection::sessionBus().baseService();
    senderName = senderName.mid(1).replace('.', '_');

    QString requestPath = QString("/org/freedesktop/portal/desktop/request/%1/%2")
        .arg(senderName)
        .arg(m_requestToken);

    qDebug() << "Request path:" << requestPath;

    // Connect to response signal
    QDBusConnection::sessionBus().connect(
        "org.freedesktop.portal.Desktop",
        requestPath,
        "org.freedesktop.portal.Request",
        "Response",
        this,
        SLOT(onCreateSessionResponse(uint, QVariantMap))
    );

    QVariantMap options;
    options["handle_token"] = m_requestToken;
    options["session_handle_token"] = QString("session%1").arg(m_tokenCounter);

    QDBusMessage reply = m_portalInterface->call("CreateSession", options);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        emit error(QString("CreateSession failed: %1").arg(reply.errorMessage()));
    }
}

void ScreenCastPortal::onCreateSessionResponse(uint response, const QVariantMap &results)
{
    if (response != 0) {
        emit error(QString("CreateSession rejected: %1").arg(response));
        return;
    }

    m_sessionHandle = results.value("session_handle").toString();
    qDebug() << "Session created:" << m_sessionHandle;
    selectSources();
}

void ScreenCastPortal::selectSources()
{
    m_requestToken = generateRequestToken();

    QString senderName = QDBusConnection::sessionBus().baseService();
    senderName = senderName.mid(1).replace('.', '_');

    QString requestPath = QString("/org/freedesktop/portal/desktop/request/%1/%2")
        .arg(senderName)
        .arg(m_requestToken);

    QDBusConnection::sessionBus().connect(
        "org.freedesktop.portal.Desktop",
        requestPath,
        "org.freedesktop.portal.Request",
        "Response",
        this,
        SLOT(onSelectSourcesResponse(uint, QVariantMap))
    );

    QVariantMap options;
    options["handle_token"] = m_requestToken;
    options["types"] = QVariant::fromValue<uint>(1); // 1 = MONITOR
    options["multiple"] = false;
    options["cursor_mode"] = QVariant::fromValue<uint>(2); // 2 = EMBEDDED (show cursor)

    QDBusMessage reply = m_portalInterface->call(
        "SelectSources",
        QVariant::fromValue(QDBusObjectPath(m_sessionHandle)),
        options
    );

    if (reply.type() == QDBusMessage::ErrorMessage) {
        emit error(QString("SelectSources failed: %1").arg(reply.errorMessage()));
    }
}

void ScreenCastPortal::onSelectSourcesResponse(uint response, const QVariantMap &results)
{
    Q_UNUSED(results);

    if (response != 0) {
        emit error(QString("SelectSources rejected: %1").arg(response));
        return;
    }

    qDebug() << "Sources selected";
    startStream();
}

void ScreenCastPortal::startStream()
{
    m_requestToken = generateRequestToken();

    QString senderName = QDBusConnection::sessionBus().baseService();
    senderName = senderName.mid(1).replace('.', '_');

    QString requestPath = QString("/org/freedesktop/portal/desktop/request/%1/%2")
        .arg(senderName)
        .arg(m_requestToken);

    QDBusConnection::sessionBus().connect(
        "org.freedesktop.portal.Desktop",
        requestPath,
        "org.freedesktop.portal.Request",
        "Response",
        this,
        SLOT(onStartResponse(uint, QVariantMap))
    );

    QVariantMap options;
    options["handle_token"] = m_requestToken;

    QDBusMessage reply = m_portalInterface->call(
        "Start",
        QVariant::fromValue(QDBusObjectPath(m_sessionHandle)),
        "", // parent_window
        options
    );

    if (reply.type() == QDBusMessage::ErrorMessage) {
        emit error(QString("Start failed: %1").arg(reply.errorMessage()));
    }
}

void ScreenCastPortal::onStartResponse(uint response, const QVariantMap &results)
{
    if (response != 0) {
        emit error(QString("Start rejected: %1").arg(response));
        return;
    }

    qDebug() << "Start response received, results:" << results.keys();

    // Extract streams info
    QVariant streamsVariant = results.value("streams");
    if (!streamsVariant.isValid()) {
        emit error("No streams in response");
        return;
    }

    // streams is a(ua{sv}) - array of (node_id, properties)
    const QDBusArgument &streamsArg = streamsVariant.value<QDBusArgument>();
    streamsArg.beginArray();
    if (!streamsArg.atEnd()) {
        streamsArg.beginStructure();
        uint nodeId;
        streamsArg >> nodeId;
        m_pipewireNode = nodeId;
        // Skip properties map
        QVariantMap props;
        streamsArg >> props;
        streamsArg.endStructure();
        qDebug() << "Stream node:" << m_pipewireNode << "props:" << props;
    }
    streamsArg.endArray();

    // Get PipeWire fd
    QDBusMessage fdCall = QDBusMessage::createMethodCall(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.ScreenCast",
        "OpenPipeWireRemote"
    );
    fdCall << QVariant::fromValue(QDBusObjectPath(m_sessionHandle));
    fdCall << QVariantMap();

    QDBusMessage fdReply = QDBusConnection::sessionBus().call(fdCall);
    if (fdReply.type() == QDBusMessage::ErrorMessage) {
        emit error(QString("OpenPipeWireRemote failed: %1").arg(fdReply.errorMessage()));
        return;
    }

    QDBusUnixFileDescriptor fdArg = fdReply.arguments().at(0).value<QDBusUnixFileDescriptor>();
    m_pipewireFd = dup(fdArg.fileDescriptor());

    m_isActive = true;
    qDebug() << "ScreenCast ready: fd=" << m_pipewireFd << "node=" << m_pipewireNode;
    emit streamReady(m_pipewireFd, m_pipewireNode);
}
