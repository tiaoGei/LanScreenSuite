#include "host_window.h"
#include "window_enumerator.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QNetworkInterface>

HostWindow::HostWindow(QWidget* parent)
    : QMainWindow(parent) {
    m_server = new NetServer(this);
    m_flushTimer = new QTimer(this);
    m_flushTimer->setInterval(16);

    m_beaconSocket = new QUdpSocket(this);
    m_beaconTimer = new QTimer(this);
    m_beaconTimer->setInterval(1000);

    setupUi();

    connect(m_server, &NetServer::clientConnected, this, &HostWindow::onClientConnected);
    connect(m_server, &NetServer::clientDisconnected, this, &HostWindow::onClientDisconnected);
    connect(m_flushTimer, &QTimer::timeout, this, &HostWindow::onFlushFrameTick);
    connect(m_beaconTimer, &QTimer::timeout, this, &HostWindow::onBeaconTick);

    onModeChanged();
    onRefreshWindows();
    updateStatusSummary();
}

HostWindow::~HostWindow() {
    if (m_beaconTimer) {
        m_beaconTimer->stop();
    }
    if (m_flushTimer) {
        m_flushTimer->stop();
    }
    m_capturer.stopCapture();
    if (m_server) {
        m_server->stop();
    }
}

CaptureMode HostWindow::currentCaptureMode() const {
    if (m_extendRadio->isChecked()) {
        return CaptureMode::ExtendDisplay;
    }
    if (m_windowRadio->isChecked()) {
        return CaptureMode::SingleWindow;
    }
    return CaptureMode::MirrorScreen;
}

WindowTarget HostWindow::selectedWindowTarget() const {
    return m_selectedWindow;
}

QString HostWindow::detectLocalIpv4() const {
    const QList<QHostAddress> addresses = QNetworkInterface::allAddresses();
    for (const QHostAddress& addr : addresses) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol &&
            !addr.isLoopback() &&
            !addr.isLinkLocal()) {
            return addr.toString();
        }
    }
    return QStringLiteral("127.0.0.1");
}

int HostWindow::jpegQualityFromBitrate() const {
    const int mapped = 88 + ((m_bitrateMbps - 4) * 7) / 26;
    return qBound(88, mapped, 95);
}

int HostWindow::maxCaptureWidthFromBitrate() const {
    return 0; // 保持原生 Retina 全分辨率
}

void HostWindow::applyCaptureSource() {
    if (!m_streaming) {
        m_capturer.stopCapture();
        return;
    }

    const CaptureMode mode = currentCaptureMode();
    const int maxW = maxCaptureWidthFromBitrate();
    const int q = jpegQualityFromBitrate();

    if (mode == CaptureMode::SingleWindow && m_selectedWindow.windowId != 0) {
        m_capturer.startCaptureWindow(m_selectedWindow.windowId, maxW, q);
    } else if (mode == CaptureMode::MirrorScreen) {
        m_capturer.startCaptureMainScreen(maxW, q);
    } else {
        m_capturer.stopCapture();
    }
}

void HostWindow::setupUi() {
    setWindowTitle(QStringLiteral("LanScreenSuite 发送端控制面板"));
    resize(460, 420);

    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* rootLayout = new QVBoxLayout(central);

    auto* netGroup = new QGroupBox(QStringLiteral("连接与状态"), central);
    auto* netForm = new QFormLayout(netGroup);

    m_ipLabel = new QLabel(detectLocalIpv4(), netGroup);
    m_ipLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    netForm->addRow(QStringLiteral("本机局域网 IP:"), m_ipLabel);

    m_portSpin = new QSpinBox(netGroup);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(DEFAULT_STREAM_PORT);
    netForm->addRow(QStringLiteral("监听端口:"), m_portSpin);

    m_clientCountLabel = new QLabel(QStringLiteral("0 台"), netGroup);
    netForm->addRow(QStringLiteral("已连接接收端:"), m_clientCountLabel);

    m_statusLabel = new QLabel(QStringLiteral("未启动"), netGroup);
    netForm->addRow(QStringLiteral("当前状态:"), m_statusLabel);

    rootLayout->addWidget(netGroup);

    auto* modeGroup = new QGroupBox(QStringLiteral("投屏模式"), central);
    auto* modeLayout = new QVBoxLayout(modeGroup);

    m_mirrorRadio = new QRadioButton(QStringLiteral("复制屏幕（主屏镜像）"), modeGroup);
    m_extendRadio = new QRadioButton(QStringLiteral("扩展屏幕（1920x1080 虚拟副屏，待接入）"), modeGroup);
    m_windowRadio = new QRadioButton(QStringLiteral("独立窗口（单窗口捕获）"), modeGroup);
    m_mirrorRadio->setChecked(true);

    modeLayout->addWidget(m_mirrorRadio);
    modeLayout->addWidget(m_extendRadio);
    modeLayout->addWidget(m_windowRadio);

    auto* winRow = new QHBoxLayout();
    m_windowCombo = new QComboBox(modeGroup);
    m_refreshWinBtn = new QPushButton(QStringLiteral("刷新"), modeGroup);
    winRow->addWidget(m_windowCombo, 1);
    winRow->addWidget(m_refreshWinBtn);
    modeLayout->addLayout(winRow);

    rootLayout->addWidget(modeGroup);

    auto* paramGroup = new QGroupBox(QStringLiteral("推流参数"), central);
    auto* paramLayout = new QHBoxLayout(paramGroup);

    paramLayout->addWidget(new QLabel(QStringLiteral("码率上限:"), paramGroup));
    m_bitrateSlider = new QSlider(Qt::Horizontal, paramGroup);
    m_bitrateSlider->setRange(4, 30);
    m_bitrateSlider->setValue(m_bitrateMbps);
    m_bitrateValueLabel = new QLabel(QStringLiteral("%1 Mbps").arg(m_bitrateMbps), paramGroup);
    m_bitrateValueLabel->setMinimumWidth(68);

    paramLayout->addWidget(m_bitrateSlider, 1);
    paramLayout->addWidget(m_bitrateValueLabel);
    rootLayout->addWidget(paramGroup);

    m_toggleStreamBtn = new QPushButton(QStringLiteral("开始监听并推流"), central);
    m_toggleStreamBtn->setMinimumHeight(36);
    rootLayout->addWidget(m_toggleStreamBtn);

    auto* futureHint = new QLabel(
        QStringLiteral("预留扩展模块：局域网文件传输 (LocalSend) / 一对多广播控制 (极域)"),
        central);
    futureHint->setStyleSheet(QStringLiteral("color: #666666; font-size: 12px;"));
    futureHint->setWordWrap(true);
    rootLayout->addWidget(futureHint);

    connect(m_toggleStreamBtn, &QPushButton::clicked, this, &HostWindow::onToggleStream);
    connect(m_mirrorRadio, &QRadioButton::toggled, this, &HostWindow::onModeChanged);
    connect(m_extendRadio, &QRadioButton::toggled, this, &HostWindow::onModeChanged);
    connect(m_windowRadio, &QRadioButton::toggled, this, &HostWindow::onModeChanged);
    connect(m_refreshWinBtn, &QPushButton::clicked, this, &HostWindow::onRefreshWindows);
    connect(m_windowCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &HostWindow::onWindowSelectionChanged);
    connect(m_bitrateSlider, &QSlider::valueChanged, this, &HostWindow::onBitrateChanged);
}

void HostWindow::onToggleStream() {
    if (!m_streaming) {
        const uint16_t port = static_cast<uint16_t>(m_portSpin->value());
        if (!m_server->start(port)) {
            m_statusLabel->setText(QStringLiteral("监听失败（端口 %1 可能被占用）").arg(port));
            return;
        }
        m_streaming = true;
        m_sentFrames = 0;
        m_portSpin->setEnabled(false);
        m_toggleStreamBtn->setText(QStringLiteral("停止推流"));
        applyCaptureSource();
        m_flushTimer->start();
        m_beaconTimer->start();
        onBeaconTick();
        m_server->broadcast(PacketType::HEARTBEAT, QByteArray("host_ready"));
    } else {
        m_beaconTimer->stop();
        m_flushTimer->stop();
        m_capturer.stopCapture();
        m_server->stop();
        m_streaming = false;
        m_portSpin->setEnabled(true);
        m_toggleStreamBtn->setText(QStringLiteral("开始监听并推流"));
    }
    updateStatusSummary();
}

void HostWindow::onBeaconTick() {
    if (!m_streaming || !m_beaconSocket) {
        return;
    }
    const quint16 streamPort = static_cast<quint16>(m_portSpin->value());
    const quint16 discoverPort = static_cast<quint16>(DEFAULT_STREAM_PORT + 1);
    const QByteArray payload = QStringLiteral("LANSCREEN_HOST:%1").arg(streamPort).toUtf8();

    m_beaconSocket->writeDatagram(payload, QHostAddress::Broadcast, discoverPort);
    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& iface : ifaces) {
        if (!(iface.flags() & QNetworkInterface::IsUp) ||
            !(iface.flags() & QNetworkInterface::IsRunning) ||
            (iface.flags() & QNetworkInterface::IsLoopBack)) {
            continue;
        }
        const QList<QNetworkAddressEntry> entries = iface.addressEntries();
        for (const QNetworkAddressEntry& entry : entries) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.broadcast().isNull()) {
                m_beaconSocket->writeDatagram(payload, entry.broadcast(), discoverPort);
            }
        }
    }
}

void HostWindow::onModeChanged() {
    const bool isWindowMode = m_windowRadio->isChecked();
    m_windowCombo->setEnabled(isWindowMode);
    m_refreshWinBtn->setEnabled(isWindowMode);
    if (isWindowMode && m_windowCombo->currentIndex() >= 0) {
        onWindowSelectionChanged(m_windowCombo->currentIndex());
    } else {
        applyCaptureSource();
    }
    updateStatusSummary();
}

void HostWindow::onRefreshWindows() {
    const QVector<WindowInfo> macWindows = enumerateMacWindows();

    m_windows.clear();
    m_windows.reserve(macWindows.size());
    for (const WindowInfo& info : macWindows) {
        m_windows.append({info.windowId, info.title, info.ownerName});
    }

    m_windowCombo->blockSignals(true);
    m_windowCombo->clear();
    for (const WindowTarget& win : m_windows) {
        m_windowCombo->addItem(
            QStringLiteral("[%1] %2 - %3").arg(win.windowId).arg(win.ownerName).arg(win.title));
    }
    m_windowCombo->blockSignals(false);

    if (!m_windows.isEmpty()) {
        m_windowCombo->setCurrentIndex(0);
        onWindowSelectionChanged(0);
    } else {
        m_selectedWindow = {};
        m_windowCombo->addItem(QStringLiteral("（未检测到可见窗口）"));
        applyCaptureSource();
        updateStatusSummary();
    }
}

void HostWindow::onWindowSelectionChanged(int index) {
    if (index >= 0 && index < m_windows.size()) {
        m_selectedWindow = m_windows[index];
    } else {
        m_selectedWindow = {};
    }
    applyCaptureSource();
    updateStatusSummary();
}

void HostWindow::onBitrateChanged(int value) {
    m_bitrateMbps = value;
    m_bitrateValueLabel->setText(QStringLiteral("%1 Mbps").arg(m_bitrateMbps));
    applyCaptureSource();
}

void HostWindow::onFlushFrameTick() {
    if (!m_streaming || m_server->clientCount() <= 0) {
        return;
    }

    if (m_server->maxPendingBytes() > 350 * 1024) {
        return;
    }

    const QByteArray frame = m_capturer.takeLatestFrame();
    if (frame.isEmpty()) {
        return;
    }

    m_server->broadcast(PacketType::VIDEO_FRAME, frame);
    ++m_sentFrames;
}

void HostWindow::onClientConnected(const QString& ip) {
    Q_UNUSED(ip);
    updateStatusSummary();
}

void HostWindow::onClientDisconnected(const QString& ip) {
    Q_UNUSED(ip);
    updateStatusSummary();
}

void HostWindow::updateStatusSummary() {
    m_clientCountLabel->setText(QStringLiteral("%1 台").arg(m_server->clientCount()));

    QString modeName = QStringLiteral("复制屏幕");
    if (m_extendRadio->isChecked()) {
        modeName = QStringLiteral("扩展屏幕");
    } else if (m_windowRadio->isChecked()) {
        if (!m_selectedWindow.title.isEmpty()) {
            modeName = QStringLiteral("独立窗口(%1)").arg(m_selectedWindow.title);
        } else {
            modeName = QStringLiteral("独立窗口");
        }
    }

    if (!m_streaming) {
        m_statusLabel->setText(QStringLiteral("已停止 | 模式: %1").arg(modeName));
    } else {
        m_statusLabel->setText(QStringLiteral("监听中（自动广播中） | 模式: %1").arg(modeName));
    }
}