#include "stream_window.h"
#include <QPainter>
#include <QRectF>
#include <QColor>
#include <QFont>
#include <algorithm>

StreamWindow::StreamWindow(QWidget* parent)
    : QWidget(parent) {
    setWindowTitle(QStringLiteral("LanScreenSuite 接收端"));
    resize(1280, 720);
    setStyleSheet(QStringLiteral("background-color: #111111;"));

    m_fpsTimer.start();

    m_currentFrame = QImage(1280, 720, QImage::Format_RGB32);
    m_currentFrame.fill(QColor(28, 32, 42));
    QPainter p(&m_currentFrame);
    p.setPen(QColor(220, 225, 235));
    p.setFont(QFont(QStringLiteral("Sans Serif"), 24));
    p.drawText(m_currentFrame.rect(), Qt::AlignCenter,
               QStringLiteral("接收端已就绪（等待视频帧流）\n双击画面或 F11 切换全屏 | Esc 退出全屏 | Ctrl+I 切换状态"));
}

void StreamWindow::updateFrame(const QImage& frame, double latencyMs, double fps) {
    if (!frame.isNull()) {
        m_currentFrame = frame;
    }
    m_latencyMs = latencyMs;
    m_fps = fps;
    update();
}

void StreamWindow::onEncodedFrameReceived(const QByteArray& encodedBytes) {
    if (encodedBytes.isEmpty()) {
        return;
    }

    QImage img;
    if (!img.loadFromData(encodedBytes, "JPG") || img.isNull()) {
        return;
    }

    ++m_framesInWindow;
    const qint64 elapsedMs = m_fpsTimer.elapsed();
    if (elapsedMs >= 500) {
        m_fps = (static_cast<double>(m_framesInWindow) * 1000.0) / static_cast<double>(elapsedMs);
        m_framesInWindow = 0;
        m_fpsTimer.restart();
    }

    updateFrame(img, 0.0, m_fps);
}

void StreamWindow::setConnectionStateText(const QString& text) {
    m_stateText = text;
    update();
}

void StreamWindow::toggleFullScreenMode() {
    if (isFullScreen()) {
        showNormal();
    } else {
        showFullScreen();
    }
}

void StreamWindow::exitFullScreenMode() {
    if (isFullScreen()) {
        showNormal();
    }
}

void StreamWindow::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);

    if (!m_currentFrame.isNull()) {
        const QSize targetSize = m_currentFrame.size().scaled(size(), Qt::KeepAspectRatio);
        const int x = (width() - targetSize.width()) / 2;
        const int y = (height() - targetSize.height()) / 2;
        const QRect dstRect(x, y, targetSize.width(), targetSize.height());

        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawImage(dstRect, m_currentFrame);
    }

    if (m_showOverlay) {
        const QRect boxRect(16, 16, 300, 74);
        painter.fillRect(boxRect, QColor(0, 0, 0, 165));
        painter.setPen(QColor(240, 240, 240));
        painter.setFont(QFont(QStringLiteral("Monospace"), 11));
        const QString info = QStringLiteral("状态: %1\n延迟: %2 ms | 帧率: %3 FPS")
                                 .arg(m_stateText)
                                 .arg(m_latencyMs, 0, 'f', 1)
                                 .arg(m_fps, 0, 'f', 1);
        painter.drawText(boxRect.adjusted(10, 8, -10, -8), Qt::AlignLeft | Qt::AlignTop, info);
    }
}

void StreamWindow::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        toggleFullScreenMode();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void StreamWindow::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_F11) {
        toggleFullScreenMode();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        exitFullScreenMode();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_I && (event->modifiers() & Qt::ControlModifier)) {
        m_showOverlay = !m_showOverlay;
        update();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}