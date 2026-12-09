#pragma once
#include <QByteArray>
#include <QMutex>
#include <QtGlobal>

struct ScreenCapturePrivate;

class ScreenCapturer {
public:
    ScreenCapturer();
    ~ScreenCapturer();

    // maxPixelWidth <= 0 表示使用原生 Retina 物理像素宽度；jpegQuality 建议 90~95
    bool startCaptureMainScreen(int maxPixelWidth = 0, int jpegQuality = 93);
    bool startCaptureWindow(quint32 windowId, int maxPixelWidth = 0, int jpegQuality = 93);
    void stopCapture();

    QByteArray takeLatestFrame();
    void updateLatestFrame(const QByteArray& frame);

private:
    ScreenCapturePrivate* m_d = nullptr;
    QMutex m_mutex;
    QByteArray m_latestFrame;
    bool m_hasNewFrame = false;
};