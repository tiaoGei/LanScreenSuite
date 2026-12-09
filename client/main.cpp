#include <QApplication>
#include <QUdpSocket>
#include <QNetworkDatagram>
#include <QHostAddress>
#include <QElapsedTimer>
#include <QTimer>
#include <QString>
#include "connect_dialog.h"
#include "ip_history.h"
#include "net_client.h"
#include "protocol.h"
#include "stream_window.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    IpHistory history;
    StreamWindow win;
    NetClient client;

    QString currentIp;
    quint16 currentPort = DEFAULT_STREAM_PORT;
    bool isConnected = false;
    bool isConnecting = false;
    bool manualDialogOpen = false;
    QElapsedTimer lastAttemptTimer;

    ConnectDialog* activeDialog = nullptr;

    auto startConnect = [&](const QString& ip, quint16 port) {
        const QString cleanIp = ip.trimmed();
        if (cleanIp.isEmpty() || port == 0) {
            return;
        }
        currentIp = cleanIp;
        currentPort = port;
        isConnecting = true;
        lastAttemptTimer.restart();
        win.setConnectionStateText(QStringLiteral("连接中 (%1:%2) ...").arg(currentIp).arg(currentPort));
        client.connectToHost(currentIp, currentPort);
    };

    // 1. UDP 自动发现发送端广播（端口 DEFAULT_STREAM_PORT + 1，即 29501）
    const quint16 discoverPort = static_cast<quint16>(DEFAULT_STREAM_PORT + 1);
    QUdpSocket discoverSocket;
    discoverSocket.bind(QHostAddress::AnyIPv4, discoverPort,
                        QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);

    QObject::connect(&discoverSocket, &QUdpSocket::readyRead, &win, [&]() {
        while (discoverSocket.hasPendingDatagrams()) {
            const QNetworkDatagram datagram = discoverSocket.receiveDatagram();
            const QString msg = QString::fromUtf8(datagram.data()).trimmed();
            if (!msg.startsWith(QStringLiteral("LANSCREEN_HOST:"))) {
                continue;
            }

            bool ok = false;
            const quint16 hostPort = msg.section(QLatin1Char(':'), 1, 1).toUShort(&ok);
            if (!ok || hostPort == 0) {
                continue;
            }

            QHostAddress sender = datagram.senderAddress();
            if (sender.protocol() == QAbstractSocket::IPv6Protocol) {
                bool converted = false;
                const QHostAddress v4(sender.toIPv4Address(&converted));
                if (converted) {
                    sender = v4;
                }
            }
            const QString discoveredIp = sender.toString();
            if (discoveredIp.isEmpty()) {
                continue;
            }

            if (isConnected) {
                continue;
            }

            const bool isDifferentTarget = (discoveredIp != currentIp || hostPort != currentPort);
            const bool retryReady = !isConnecting || !lastAttemptTimer.isValid() || lastAttemptTimer.elapsed() >= 2500;
            if (isDifferentTarget || retryReady) {
                if (activeDialog && activeDialog->isVisible()) {
                    activeDialog->accept();
                }
                startConnect(discoveredIp, hostPort);
            }
        }
    });

    // 2. TCP 连接状态与错误回调
    QObject::connect(&client, &NetClient::connected, &win, [&]() {
        isConnected = true;
        isConnecting = false;
        history.recordSuccess(currentIp, currentPort);
        win.setConnectionStateText(QStringLiteral("已连接 %1:%2").arg(currentIp).arg(currentPort));
        if (activeDialog && activeDialog->isVisible()) {
            activeDialog->accept();
        }
    });

    QObject::connect(&client, &NetClient::disconnected, &win, [&]() {
        isConnected = false;
        isConnecting = false;
        win.setConnectionStateText(QStringLiteral("已断开（等待发送端广播自动重连...）"));
    });

    QObject::connect(&client, &NetClient::errorOccurred, &win, [&](const QString& msg) {
        if (!isConnected) {
            isConnecting = false;
            win.setConnectionStateText(QStringLiteral("等待发送端 (%1)").arg(msg));
            if (activeDialog && activeDialog->isVisible()) {
                activeDialog->setStatusText(QStringLiteral("连接失败: %1").arg(msg), true);
            }
        }
    });

    QObject::connect(&client, &NetClient::packetReceived, &win,
                     [&win](const PacketHeader& header, const QByteArray& payload) {
                         if (header.type == PacketType::VIDEO_FRAME) {
                             win.onEncodedFrameReceived(payload, header.timestamp);
                         }
                     });

    win.show();

    // 3. 启动策略：命令行参数 > 1.5 秒内 UDP 自动发现 > 历史记录直连 > 手动输入弹窗
    if (argc >= 2) {
        const QString argIp = QString::fromUtf8(argv[1]);
        const quint16 argPort = (argc >= 3) ? static_cast<quint16>(QString::fromUtf8(argv[2]).toUInt())
                                            : DEFAULT_STREAM_PORT;
        startConnect(argIp, argPort);
    } else {
        win.setConnectionStateText(QStringLiteral("正在自动搜索局域网发送端..."));
        QTimer::singleShot(1500, &win, [&]() {
            if (isConnected || isConnecting || manualDialogOpen) {
                return;
            }
            const QString last = history.lastUsedEntry();
            HostEndpoint ep;
            if (!last.isEmpty() && IpHistory::parseEntry(last, ep)) {
                startConnect(ep.ip, ep.port);
            } else {
                manualDialogOpen = true;
                ConnectDialog dlg(&history, &win);
                activeDialog = &dlg;
                QObject::connect(&dlg, &ConnectDialog::connectRequested, &win,
                                 [&](const QString& ip, uint16_t port) {
                                     startConnect(ip, port);
                                 });
                dlg.exec();
                activeDialog = nullptr;
                manualDialogOpen = false;
            }
        });
    }

    return app.exec();
}