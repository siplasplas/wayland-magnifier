#ifndef WAYLANDMAGNIFIERWINDOW_H
#define WAYLANDMAGNIFIERWINDOW_H

#include <QWidget>
#include <QPixmap>
#include <QPoint>
#include <QImage>
#include <QTimer>
#include <QLabel>
#include <QMenu>

class ScreenCastPortal;
class PipeWireStream;

class WaylandMagnifierWindow : public QWidget
{
    Q_OBJECT

public:
    explicit WaylandMagnifierWindow(QWidget *parent = nullptr);
    ~WaylandMagnifierWindow();

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    void onStreamReady(int fd, uint nodeId);
    void onFrameReady();
    void onPortalError(const QString &message);
    void onStreamError(const QString &message);
    void onCaptureTimer();
    void copyRgbHex();
    void copyRgbDecimal();
    void copyPosition();

private:
    void updateMagnifiedImage();
    void refreshFrozenImage();
    void updateStatusBar();
    void updateInspectorPosition(const QPoint &localPos);
    QColor getPixelAtLocalPos(const QPoint &localPos, QPoint *sourcePixel = nullptr);
    void startPortal();

    ScreenCastPortal *m_portal;
    PipeWireStream *m_stream;
    QTimer *m_captureTimer;

    // Layout
    int m_imageAreaHeight;
    int m_statusBarHeight;

    // Magnification
    int m_zoomFactor;
    int m_captureSize;
    QPixmap m_frozenImage;
    QImage m_fullFrame;
    QImage m_capturedRegion;  // Unscaled captured region for color picking
    QPoint m_captureOrigin;   // Origin of captured region in full frame

    // State
    bool m_isCapturing;
    bool m_isInspecting;  // Inspecting frozen image (mouse inside window)
    QPoint m_dragStartPos;
    bool m_isDragging;
    bool m_streamActive;
    QString m_statusMessage;

    // Inspector (when frozen)
    QPoint m_inspectorPos;     // Position in local widget coordinates
    QPoint m_inspectorPixel;   // Position in source image pixels
    QColor m_inspectorColor;   // Color at inspector position

    // Context menu
    QMenu *m_contextMenu;
};

#endif // WAYLANDMAGNIFIERWINDOW_H
