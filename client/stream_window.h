#pragma once
#include <QWidget>
#include <QImage>
#include <QString>
#include <QByteArray>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

class StreamWindow : public QWidget {
    Q_OBJECT
public:
    explicit StreamWindow(QWidget* parent = nullptr);
    ~StreamWindow() override;

    void updateFrame(const QImage& frame, double latencyMs, double fps);
    void onEncodedFrameReceived(const QByteArray& encodedBytes, uint64_t senderTimestampUs = 0);
    void setConnectionStateText(const QString& text);
    void toggleFullScreenMode();
    void exitFullScreenMode();

signals:
    void reconnectRequested();
    void disconnectRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void decodeLoop();

    QImage m_currentFrame;
    QString m_stateText = QStringLiteral("未连接");
    double m_latencyMs = 0.0;
    double m_fps = 0.0;
    bool m_showOverlay = true;

    std::mutex m_decodeMutex;
    std::condition_variable m_decodeCv;
    QByteArray m_pendingEncoded;
    uint64_t m_pendingTimestampUs = 0;
    bool m_hasPendingFrame = false;
    bool m_stopDecode = false;
    std::thread m_decodeThread;

    QElapsedTimer m_fpsTimer;
    int m_framesInWindow = 0;
};