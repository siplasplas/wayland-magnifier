#include "WaylandMagnifierWindow.h"
#include "ScreenCastPortal.h"
#include "PipeWireStream.h"
#include <QPainter>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QCloseEvent>
#include <QCursor>
#include <QApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QClipboard>
#include <QDebug>

WaylandMagnifierWindow::WaylandMagnifierWindow(QWidget *parent)
    : QWidget(parent)
    , m_portal(new ScreenCastPortal(this))
    , m_stream(new PipeWireStream(this))
    , m_captureTimer(new QTimer(this))
    , m_imageAreaHeight(400)
    , m_statusBarHeight(24)
    , m_zoomFactor(4)
    , m_captureSize(100)
    , m_isCapturing(false)
    , m_isInspecting(false)
    , m_isDragging(false)
    , m_streamActive(false)
    , m_statusMessage("Click to start screen capture...")
    , m_contextMenu(nullptr)
{
    setWindowTitle("Wayland Magnifier");
    setFixedSize(400, m_imageAreaHeight + m_statusBarHeight);

    setWindowFlags(Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, false);
    setMouseTracking(true);

    // Connect portal signals
    connect(m_portal, &ScreenCastPortal::streamReady, this, &WaylandMagnifierWindow::onStreamReady);
    connect(m_portal, &ScreenCastPortal::error, this, &WaylandMagnifierWindow::onPortalError);

    // Connect stream signals
    connect(m_stream, &PipeWireStream::frameReady, this, &WaylandMagnifierWindow::onFrameReady);
    connect(m_stream, &PipeWireStream::error, this, &WaylandMagnifierWindow::onStreamError);

    // Setup capture timer for polling cursor position (Wayland workaround)
    connect(m_captureTimer, &QTimer::timeout, this, &WaylandMagnifierWindow::onCaptureTimer);

    // Initial image
    m_frozenImage = QPixmap(width(), m_imageAreaHeight);
    m_frozenImage.fill(Qt::black);

    // Initialize inspector to center
    m_inspectorPos = QPoint(width() / 2, m_imageAreaHeight / 2);
    m_inspectorColor = Qt::black;

    // Create context menu
    m_contextMenu = new QMenu(this);
    m_contextMenu->addAction("Copy RGB (#RRGGBB)", this, &WaylandMagnifierWindow::copyRgbHex);
    m_contextMenu->addAction("Copy RGB (R, G, B)", this, &WaylandMagnifierWindow::copyRgbDecimal);
    m_contextMenu->addSeparator();
    m_contextMenu->addAction("Copy position", this, &WaylandMagnifierWindow::copyPosition);
}

WaylandMagnifierWindow::~WaylandMagnifierWindow()
{
    m_captureTimer->stop();
    m_stream->stop();
}

void WaylandMagnifierWindow::closeEvent(QCloseEvent *event)
{
    m_captureTimer->stop();
    m_stream->stop();
    event->accept();
    QApplication::quit();
}

bool WaylandMagnifierWindow::eventFilter(QObject *obj, QEvent *event)
{
    Q_UNUSED(obj);
    Q_UNUSED(event);
    return false;
}

void WaylandMagnifierWindow::onCaptureTimer()
{
    if (m_isCapturing && m_streamActive) {
        updateMagnifiedImage();
    }
}

void WaylandMagnifierWindow::startPortal()
{
    m_statusMessage = "Waiting for user consent...";
    update();
    m_portal->start();
}

void WaylandMagnifierWindow::onStreamReady(int fd, uint nodeId)
{
    qDebug() << "Stream ready, starting PipeWire capture...";
    m_statusMessage = "Starting stream...";
    update();

    if (m_stream->start(fd, nodeId)) {
        m_streamActive = true;
        m_statusMessage = "Ready! Hold LMB and move mouse.";
    } else {
        m_statusMessage = "Stream start error!";
    }
    update();
}

void WaylandMagnifierWindow::onFrameReady()
{
    m_fullFrame = m_stream->currentFrame();
    if (m_isCapturing) {
        updateMagnifiedImage();
    }
}

void WaylandMagnifierWindow::onPortalError(const QString &message)
{
    m_statusMessage = "Portal error: " + message;
    qDebug() << "Portal error:" << message;
    update();
}

void WaylandMagnifierWindow::onStreamError(const QString &message)
{
    m_statusMessage = "Stream error: " + message;
    qDebug() << "Stream error:" << message;
    update();
}

void WaylandMagnifierWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);

    // Draw image area
    QRect imageRect(0, 0, width(), m_imageAreaHeight);

    if (!m_streamActive) {
        // Show status message
        painter.fillRect(imageRect, Qt::black);
        painter.setPen(Qt::white);
        painter.drawText(imageRect, Qt::AlignCenter | Qt::TextWordWrap, m_statusMessage);
    } else {
        // Draw the frozen/captured image
        painter.drawPixmap(0, 0, m_frozenImage);

        // Draw crosshair at inspector position (not always center when frozen)
        if (!m_isCapturing && !m_capturedRegion.isNull()) {
            painter.setPen(QPen(Qt::red, 2));
            int cx = m_inspectorPos.x();
            int cy = m_inspectorPos.y();
            // Horizontal line
            painter.drawLine(cx - 15, cy, cx - 5, cy);
            painter.drawLine(cx + 5, cy, cx + 15, cy);
            // Vertical line
            painter.drawLine(cx, cy - 15, cx, cy - 5);
            painter.drawLine(cx, cy + 5, cx, cy + 15);
            // Small square in center
            painter.drawRect(cx - 2, cy - 2, 4, 4);
        }
    }

    // Draw border around image area
    painter.setPen(QPen(Qt::darkGray, 1));
    painter.drawRect(imageRect.adjusted(0, 0, -1, -1));

    // Draw status bar background
    QRect statusRect(0, m_imageAreaHeight, width(), m_statusBarHeight);
    painter.fillRect(statusRect, QColor(40, 40, 40));

    // Draw status bar content
    painter.setPen(Qt::white);
    QFont statusFont = painter.font();
    statusFont.setPointSize(9);
    painter.setFont(statusFont);

    if (!m_streamActive) {
        painter.drawText(statusRect.adjusted(8, 0, 0, 0), Qt::AlignVCenter, "WAITING");
    } else if (m_isCapturing) {
        painter.setPen(QColor(100, 255, 100));
        painter.drawText(statusRect.adjusted(8, 0, 0, 0), Qt::AlignVCenter,
            QString("CAPTURING  |  Zoom: %1x").arg(m_zoomFactor));
    } else {
        // Frozen - show full info
        QString hexColor = m_inspectorColor.name().toUpper();
        QString rgbDecimal = QString("%1, %2, %3")
            .arg(m_inspectorColor.red())
            .arg(m_inspectorColor.green())
            .arg(m_inspectorColor.blue());

        // Draw color swatch
        QRect swatchRect(8, m_imageAreaHeight + 4, 16, 16);
        painter.fillRect(swatchRect, m_inspectorColor);
        painter.setPen(Qt::gray);
        painter.drawRect(swatchRect);

        // Status text
        painter.setPen(Qt::white);
        QString statusText = QString("  %1  |  %2  |  Pos: %3,%4  |  %5x")
            .arg(hexColor)
            .arg(rgbDecimal)
            .arg(m_inspectorPixel.x())
            .arg(m_inspectorPixel.y())
            .arg(m_zoomFactor);
        painter.drawText(statusRect.adjusted(28, 0, 0, 0), Qt::AlignVCenter, statusText);
    }
}

void WaylandMagnifierWindow::updateMagnifiedImage()
{
    if (m_fullFrame.isNull()) {
        return;
    }

    // Get screen info for proper coordinate mapping
    QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen) return;
    qreal dpr = screen->devicePixelRatio();

    // Get cursor position (global screen coordinates)
    QPoint cursorPos = QCursor::pos();

    // Scale by DPR since PipeWire frame is in physical pixels
    int globalX = static_cast<int>(cursorPos.x() * dpr);
    int globalY = static_cast<int>(cursorPos.y() * dpr);

    int frameX = globalX - m_captureSize / 2;
    int frameY = globalY - m_captureSize / 2;

    // Clamp to frame bounds
    frameX = qBound(0, frameX, m_fullFrame.width() - m_captureSize);
    frameY = qBound(0, frameY, m_fullFrame.height() - m_captureSize);

    // Store capture origin for coordinate calculations
    m_captureOrigin = QPoint(frameX, frameY);

    // Extract region around cursor
    m_capturedRegion = m_fullFrame.copy(frameX, frameY, m_captureSize, m_captureSize);

    // Scale with no smoothing for pixel-perfect magnification
    QImage scaled = m_capturedRegion.scaled(width(), m_imageAreaHeight, Qt::KeepAspectRatio, Qt::FastTransformation);
    m_frozenImage = QPixmap::fromImage(scaled);

    // Draw grid overlay
    QPainter painter(&m_frozenImage);
    int pixelSize = m_frozenImage.width() / m_captureSize;
    if (pixelSize >= 3) {
        painter.setPen(QPen(QColor(80, 80, 80, 100), 1));
        for (int x = 0; x < m_frozenImage.width(); x += pixelSize) {
            painter.drawLine(x, 0, x, m_frozenImage.height());
        }
        for (int y = 0; y < m_frozenImage.height(); y += pixelSize) {
            painter.drawLine(0, y, m_frozenImage.width(), y);
        }
    }

    // When capturing, crosshair is always in center
    if (m_isCapturing) {
        painter.setPen(QPen(Qt::red, 2));
        int centerX = m_frozenImage.width() / 2;
        int centerY = m_frozenImage.height() / 2;
        painter.drawLine(centerX - 15, centerY, centerX - 5, centerY);
        painter.drawLine(centerX + 5, centerY, centerX + 15, centerY);
        painter.drawLine(centerX, centerY - 15, centerX, centerY - 5);
        painter.drawLine(centerX, centerY + 5, centerX, centerY + 15);
        painter.drawRect(centerX - 2, centerY - 2, 4, 4);

        // Update inspector to center
        m_inspectorPos = QPoint(width() / 2, m_imageAreaHeight / 2);
        m_inspectorPixel = QPoint(globalX, globalY);
        m_inspectorColor = m_capturedRegion.pixelColor(m_captureSize / 2, m_captureSize / 2);
    }

    update();
}

void WaylandMagnifierWindow::refreshFrozenImage()
{
    if (m_capturedRegion.isNull()) {
        return;
    }

    // Recalculate capture size based on zoom
    m_captureSize = 400 / m_zoomFactor;

    // Re-extract region from full frame at new size, centered on previous capture center
    if (!m_fullFrame.isNull()) {
        int centerX = m_captureOrigin.x() + m_capturedRegion.width() / 2;
        int centerY = m_captureOrigin.y() + m_capturedRegion.height() / 2;

        int frameX = centerX - m_captureSize / 2;
        int frameY = centerY - m_captureSize / 2;

        // Clamp to frame bounds
        frameX = qBound(0, frameX, m_fullFrame.width() - m_captureSize);
        frameY = qBound(0, frameY, m_fullFrame.height() - m_captureSize);

        m_captureOrigin = QPoint(frameX, frameY);
        m_capturedRegion = m_fullFrame.copy(frameX, frameY, m_captureSize, m_captureSize);
    }

    // Scale with no smoothing for pixel-perfect magnification
    QImage scaled = m_capturedRegion.scaled(width(), m_imageAreaHeight, Qt::KeepAspectRatio, Qt::FastTransformation);
    m_frozenImage = QPixmap::fromImage(scaled);

    // Draw grid overlay
    QPainter painter(&m_frozenImage);
    int pixelSize = m_frozenImage.width() / m_captureSize;
    if (pixelSize >= 3) {
        painter.setPen(QPen(QColor(80, 80, 80, 100), 1));
        for (int x = 0; x < m_frozenImage.width(); x += pixelSize) {
            painter.drawLine(x, 0, x, m_frozenImage.height());
        }
        for (int y = 0; y < m_frozenImage.height(); y += pixelSize) {
            painter.drawLine(0, y, m_frozenImage.width(), y);
        }
    }

    // Update inspector position to stay on same pixel
    updateInspectorPosition(m_inspectorPos);
    update();
}

QColor WaylandMagnifierWindow::getPixelAtLocalPos(const QPoint &localPos, QPoint *sourcePixel)
{
    if (m_capturedRegion.isNull()) {
        return Qt::black;
    }

    // Calculate which pixel in the captured region this corresponds to
    int pixelSize = m_frozenImage.width() / m_captureSize;
    if (pixelSize < 1) pixelSize = 1;

    int regionX = localPos.x() / pixelSize;
    int regionY = localPos.y() / pixelSize;

    // Clamp to region bounds
    regionX = qBound(0, regionX, m_capturedRegion.width() - 1);
    regionY = qBound(0, regionY, m_capturedRegion.height() - 1);

    if (sourcePixel) {
        // Return global pixel position
        *sourcePixel = m_captureOrigin + QPoint(regionX, regionY);
    }

    return m_capturedRegion.pixelColor(regionX, regionY);
}

void WaylandMagnifierWindow::updateInspectorPosition(const QPoint &localPos)
{
    if (m_capturedRegion.isNull() || m_isCapturing) {
        return;
    }

    // Clamp to image area
    int x = qBound(0, localPos.x(), width() - 1);
    int y = qBound(0, localPos.y(), m_imageAreaHeight - 1);

    // Snap to pixel grid center
    int pixelSize = m_frozenImage.width() / m_captureSize;
    if (pixelSize >= 1) {
        x = (x / pixelSize) * pixelSize + pixelSize / 2;
        y = (y / pixelSize) * pixelSize + pixelSize / 2;
    }

    m_inspectorPos = QPoint(x, y);
    m_inspectorColor = getPixelAtLocalPos(localPos, &m_inspectorPixel);
    update();
}

void WaylandMagnifierWindow::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
        case Qt::Key_Q:
        case Qt::Key_Escape:
            close();
            break;
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            m_zoomFactor++;
            m_captureSize = 400 / m_zoomFactor;
            if (m_isCapturing) {
                updateMagnifiedImage();
            } else if (m_streamActive) {
                refreshFrozenImage();
            }
            update();
            break;
        case Qt::Key_Minus:
            if (m_zoomFactor > 2) {
                m_zoomFactor--;
                m_captureSize = 400 / m_zoomFactor;
                if (m_isCapturing) {
                    updateMagnifiedImage();
                } else if (m_streamActive) {
                    refreshFrozenImage();
                }
                update();
            }
            break;
        case Qt::Key_Space:
        case Qt::Key_Return:
            // Start portal on space/enter if not active
            if (!m_streamActive && !m_portal->isActive()) {
                startPortal();
            }
            break;
        case Qt::Key_C:
            // Ctrl+C copies hex color
            if (event->modifiers() & Qt::ControlModifier) {
                copyRgbHex();
            }
            break;
        default:
            QWidget::keyPressEvent(event);
    }
}

void WaylandMagnifierWindow::wheelEvent(QWheelEvent *event)
{
    int delta = event->angleDelta().y();
    if (delta > 0) {
        m_zoomFactor++;
    } else if (delta < 0 && m_zoomFactor > 2) {
        m_zoomFactor--;
    }
    m_captureSize = 400 / m_zoomFactor;
    if (m_isCapturing) {
        updateMagnifiedImage();
    } else if (m_streamActive) {
        refreshFrozenImage();
    }
    update();
    event->accept();
}

void WaylandMagnifierWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (event->modifiers() & Qt::AltModifier) {
            // Alt+Left click to drag window
            m_isDragging = true;
            m_dragStartPos = event->globalPosition().toPoint() - frameGeometry().topLeft();
        } else if (!m_streamActive && !m_portal->isActive()) {
            // First click starts portal
            startPortal();
        } else if (m_streamActive && !m_capturedRegion.isNull()
                   && event->position().y() < m_imageAreaHeight) {
            // Click inside frozen image - start inspecting mode
            m_isInspecting = true;
            updateInspectorPosition(event->position().toPoint());
        } else if (m_streamActive) {
            // Click outside image area or no frozen image - start capturing
            m_isCapturing = true;
            m_captureTimer->start(16); // ~60 FPS polling
            updateMagnifiedImage();
        }
        event->accept();
    }
}

void WaylandMagnifierWindow::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (m_isDragging) {
            m_isDragging = false;
        } else if (m_isInspecting) {
            // Release inspecting mode - position stays where it is
            m_isInspecting = false;
        } else if (m_isCapturing) {
            // Release to freeze
            m_isCapturing = false;
            m_captureTimer->stop();
            // Initialize inspector to center of frozen image
            m_inspectorPos = QPoint(width() / 2, m_imageAreaHeight / 2);
            updateInspectorPosition(m_inspectorPos);
        }
        event->accept();
    }
}

void WaylandMagnifierWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (m_isDragging) {
        move(event->globalPosition().toPoint() - m_dragStartPos);
        event->accept();
    } else if (m_isInspecting) {
        // Check if mouse is still inside the image area
        QPoint pos = event->position().toPoint();
        QRect imageRect(0, 0, width(), m_imageAreaHeight);

        if (imageRect.contains(pos)) {
            // Still inside - update inspector position
            updateInspectorPosition(pos);
        } else {
            // Mouse went outside - switch to capture mode
            m_isInspecting = false;
            m_isCapturing = true;
            m_captureTimer->start(16);
            updateMagnifiedImage();
        }
        event->accept();
    } else if (m_isCapturing && m_streamActive) {
        // Check if mouse entered the window
        QPoint pos = event->position().toPoint();
        QRect imageRect(0, 0, width(), m_imageAreaHeight);

        if (imageRect.contains(pos)) {
            // Mouse entered window - freeze and switch to inspection mode
            m_isCapturing = false;
            m_captureTimer->stop();
            m_isInspecting = true;
            updateInspectorPosition(pos);
        } else {
            // Still outside - continue capturing
            updateMagnifiedImage();
        }
        event->accept();
    }
    // When frozen and not pressing button, don't update inspector
}

void WaylandMagnifierWindow::contextMenuEvent(QContextMenuEvent *event)
{
    if (m_streamActive && !m_isCapturing) {
        m_contextMenu->exec(event->globalPos());
    }
}

void WaylandMagnifierWindow::copyRgbHex()
{
    QString hex = m_inspectorColor.name().toUpper();
    QGuiApplication::clipboard()->setText(hex);
}

void WaylandMagnifierWindow::copyRgbDecimal()
{
    QString rgb = QString("%1, %2, %3")
        .arg(m_inspectorColor.red())
        .arg(m_inspectorColor.green())
        .arg(m_inspectorColor.blue());
    QGuiApplication::clipboard()->setText(rgb);
}

void WaylandMagnifierWindow::copyPosition()
{
    QString pos = QString("%1, %2").arg(m_inspectorPixel.x()).arg(m_inspectorPixel.y());
    QGuiApplication::clipboard()->setText(pos);
}
