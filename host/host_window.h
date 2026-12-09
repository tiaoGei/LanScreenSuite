#pragma once
#include <QMainWindow>
#include <QRadioButton>
#include <QComboBox>
#include <QPushButton>
#include <QSlider>
#include <QLabel>
#include <QSpinBox>
#include <QTimer>
#include <QUdpSocket>
#include <QVector>
#include <QString>
#include "net_server.h"
#include "screen_capturer.h"

enum class CaptureMode {
    MirrorScreen,
    ExtendDisplay,
    SingleWindow
};

struct WindowTarget {
    quint32 windowId = 0;
    QString title;
    QString ownerName;
};

class HostWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit HostWindow(QWidget* parent = nullptr);
    ~HostWindow() override;

    CaptureMode currentCaptureMode() const;
    WindowTarget selectedWindowTarget() const;

private slots:
    void onToggleStream();
    void onModeChanged();
    void onRefreshWindows();
    void onWindowSelectionChanged(int index);
    void onBitrateChanged(int value);
    void onFlushFrameTick();
    void onBeaconTick();
    void onClientConnected(const QString& ip);
    void onClientDisconnected(const QString& ip);

private:
    void setupUi();
    QString detectLocalIpv4() const;
    void updateStatusSummary();
    void applyCaptureSource();
    int jpegQualityFromBitrate() const;
    int maxCaptureWidthFromBitrate() const;

    NetServer* m_server = nullptr;
    ScreenCapturer m_capturer;
    QTimer* m_flushTimer = nullptr;
    QUdpSocket* m_beaconSocket = nullptr;
    QTimer* m_beaconTimer = nullptr;

    bool m_streaming = false;
    int m_bitrateMbps = 15;
    quint64 m_sentFrames = 0;
    QVector<WindowTarget> m_windows;
    WindowTarget m_selectedWindow;

    QLabel* m_ipLabel = nullptr;
    QSpinBox* m_portSpin = nullptr;
    QLabel* m_clientCountLabel = nullptr;
    QLabel* m_statusLabel = nullptr;

    QRadioButton* m_mirrorRadio = nullptr;
    QRadioButton* m_extendRadio = nullptr;
    QRadioButton* m_windowRadio = nullptr;
    QComboBox* m_windowCombo = nullptr;
    QPushButton* m_refreshWinBtn = nullptr;

    QSlider* m_bitrateSlider = nullptr;
    QLabel* m_bitrateValueLabel = nullptr;
    QPushButton* m_toggleStreamBtn = nullptr;
};