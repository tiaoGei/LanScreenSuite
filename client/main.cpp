#include <QApplication>
#include <QInputDialog>
#include <QString>
#include "net_client.h"
#include "protocol.h"
#include "stream_window.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    QString hostIp = QStringLiteral("127.0.0.1");
    int port = DEFAULT_STREAM_PORT;

    if (argc >= 2) {
        hostIp = QString::fromUtf8(argv[1]);
    } else {
        bool ok = false;
        const QString input = QInputDialog::getText(
            nullptr,
            QStringLiteral("连接发送端"),
            QStringLiteral("发送端 IP:"),
            QLineEdit::Normal,
            hostIp,
            &ok);
        if (!ok) {
            return 0;
        }
        if (!input.trimmed().isEmpty()) {
            hostIp = input.trimmed();
        }
    }

    if (argc >= 3) {
        port = QString::fromUtf8(argv[2]).toInt();
    }

    StreamWindow win;
    win.setConnectionStateText(QStringLiteral("连接中 (%1:%2)").arg(hostIp).arg(port));
    win.show();

    NetClient client;
    QObject::connect(&client, &NetClient::connected, &win, [&win, hostIp, port]() {
        win.setConnectionStateText(QStringLiteral("已连接 %1:%2").arg(hostIp).arg(port));
    });
    QObject::connect(&client, &NetClient::disconnected, &win, [&win]() {
        win.setConnectionStateText(QStringLiteral("已断开"));
    });
    QObject::connect(&client, &NetClient::packetReceived, &win,
                     [&win](const PacketHeader& header, const QByteArray& payload) {
                         if (header.type == PacketType::VIDEO_FRAME) {
                             win.onEncodedFrameReceived(payload);
                         }
                     });

    client.connectToHost(hostIp, static_cast<quint16>(port));
    return app.exec();
}