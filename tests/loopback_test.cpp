#include <QCoreApplication>
#include <QDebug>
#include <QTimer>
#include "net_server.h"
#include "net_client.h"
#include "ip_history.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    NetServer server;
    NetClient client;
    IpHistory history;

    if (!server.start(DEFAULT_STREAM_PORT)) {
        qCritical() << "Server failed to start";
        return 1;
    }
    qInfo() << "Server listening on port" << DEFAULT_STREAM_PORT;

    QObject::connect(&server, &NetServer::clientConnected, [](const QString& ip) {
        qInfo() << "[Server] Client connected:" << ip;
    });

    QObject::connect(&server, &NetServer::packetReceived,
        [&server](QTcpSocket* sock, const PacketHeader& hdr, const QByteArray& payload) {
            qInfo() << "[Server] Got packet type:" << static_cast<int>(hdr.type)
                    << "payload:" << payload;
            server.sendTo(sock, PacketType::CTRL_MSG, QByteArray("ack from host"));
        });

    QObject::connect(&client, &NetClient::connected, [&client, &history]() {
        qInfo() << "[Client] Connected to host";
        history.recordSuccess(QStringLiteral("127.0.0.1"), DEFAULT_STREAM_PORT);
        qInfo() << "[Client] History list:" << history.entries();
        client.sendPacket(PacketType::CTRL_MSG, QByteArray("hello from client"));
    });

    QObject::connect(&client, &NetClient::packetReceived,
        [&app](const PacketHeader& hdr, const QByteArray& payload) {
            qInfo() << "[Client] Got reply type:" << static_cast<int>(hdr.type)
                    << "payload:" << payload;
            QTimer::singleShot(100, &app, &QCoreApplication::quit);
        });

    client.connectToHost(QStringLiteral("127.0.0.1"), DEFAULT_STREAM_PORT);
    return app.exec();
}