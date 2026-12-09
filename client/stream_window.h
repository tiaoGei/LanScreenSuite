#pragma once
#include <QWidget>
#include <QImage>
#include <QString>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>

class StreamWindow : public QWidget {
    Q_OBJECT
public:
    explicit StreamWindow(QWidget* parent = nullptr);

    void updateFrame(const QImage& frame, double latencyMs, double fps);
    void onEncodedFrameReceived(const QByteArray& encodedBytes);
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
    QImage m_currentFrame;
    QString m_stateText = QStringLiteral("未连接");
    double m_latencyMs = 0.0;
    double m_fps = 0.0;
    bool m_showOverlay = true;

    QElapsedTimer m_fpsTimer;
    int m_framesInWindow = 0;
};