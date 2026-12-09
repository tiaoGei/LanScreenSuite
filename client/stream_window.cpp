#include "stream_window.h"
#include <QPainter>
#include <QColor>
#include <QFont>
#include <QDateTime>
#include <QMetaObject>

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

    m_decodeThread = std::thread(&StreamWindow::decodeLoop, this);
}

StreamWindow::~StreamWindow() {
    {
        std::lock_guard<std::mutex> lock(m_decodeMutex);
        m_stopDecode = true;
    }
    m_decodeCv.notify_one();
    if (m_decodeThread.joinable()) {
        m_decodeThread.join();
    }
}

void StreamWindow::updateFrame(const QImage& frame, double latencyMs, double fps) {
    if (!frame.isNull()) {
        m_currentFrame = frame;
    }
    m_latencyMs = latencyMs;
    m_fps = fps;
    update();
}

void StreamWindow::onEncodedFrameReceived(const QByteArray& encodedBytes, uint64_t senderTimestampUs) {
    if (encodedBytes.isEmpty()) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(m_decodeMutex);
        m_pendingEncoded = encodedBytes;
        m_pendingTimestampUs = senderTimestampUs;
        m_hasPendingFrame = true;
    }
    m_decodeCv.notify_one();
}

void StreamWindow::decodeLoop() {
    while (true) {
        QByteArray bytes;
        uint64_t tsUs = 0;

        {
            std::unique_lock<std::mutex> lock(m_decodeMutex);
            m_decodeCv.wait(lock, [this]() {
                return m_stopDecode || m_hasPendingFrame;
            });
            if (m_stopDecode) {
                break;
            }
            bytes.swap(m_pendingEncoded);
            tsUs = m_pendingTimestampUs;
            m_hasPendingFrame = false;
        }

        QElapsedTimer decodeTimer;
        decodeTimer.start();

        QImage img;
        if (!img.loadFromData(bytes, "JPG") || img.isNull()) {
            continue;
        }
        if (img.format() != QImage::Format_RGB32) {
            img = img.convertToFormat(QImage::Format_RGB32);
        }

        const double decodeMs = static_cast<double>(decodeTimer.nsecsElapsed()) / 1e6;

        QMetaObject::invokeMethod(this, [this, img, tsUs, decodeMs]() {
            ++m_framesInWindow;
            const qint64 elapsedMs = m_fpsTimer.elapsed();
            if (elapsedMs >= 500) {
                m_fps = (static_cast<double>(m_framesInWindow) * 1000.0) / static_cast<double>(elapsedMs);
                m_framesInWindow = 0;
                m_fpsTimer.restart();
            }

            double latMs = decodeMs;
            if (tsUs > 0) {
                const uint64_t nowUs = static_cast<uint64_t>(QDateTime::currentMSecsSinceEpoch()) * 1000ULL;
                if (nowUs >= tsUs && (nowUs - tsUs) < 5000000ULL) {
                    latMs = static_cast<double>(nowUs - tsUs) / 1000.0;
                }
            }
            updateFrame(img, latMs, m_fps);
        }, Qt::QueuedConnection);
    }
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
        const QRect boxRect(16, 16, 330, 74);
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