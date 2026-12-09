#include "net_server.h"
#include <QDateTime>
#include <QHostAddress>
#include <algorithm>
#include <cstring>

NetServer::NetServer(QObject* parent) : QObject(parent) {
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &NetServer::onNewConnection);
}

NetServer::~NetServer() {
    stop();
}

bool NetServer::start(uint16_t port) {
    if (m_server->isListening()) {
        m_server->close();
    }
    return m_server->listen(QHostAddress::AnyIPv4, port);
}

void NetServer::stop() {
    for (QTcpSocket* client : std::as_const(m_clients)) {
        client->disconnectFromHost();
        client->deleteLater();
    }
    m_clients.clear();
    m_recvBuffers.clear();
    if (m_server->isListening()) {
        m_server->close();
    }
}

qint64 NetServer::maxPendingBytes() const {
    qint64 maxBytes = 0;
    for (QTcpSocket* client : m_clients) {
        if (client->state() == QAbstractSocket::ConnectedState) {
            maxBytes = std::max(maxBytes, client->bytesToWrite());
        }
    }
    return maxBytes;
}

QByteArray NetServer::packData(PacketType type, const QByteArray& payload, uint8_t flags) const {
    PacketHeader header{};
    header.magic = PACKET_MAGIC;
    header.type = type;
    header.flags = flags;
    header.reserved = 0;
    header.payloadLen = static_cast<uint32_t>(payload.size());
    header.timestamp = static_cast<uint64_t>(QDateTime::currentMSecsSinceEpoch() * 1000ULL);

    QByteArray packet;
    packet.reserve(sizeof(PacketHeader) + payload.size());
    packet.append(reinterpret_cast<const char*>(&header), sizeof(PacketHeader));
    packet.append(payload);
    return packet;
}

void NetServer::broadcast(PacketType type, const QByteArray& payload, uint8_t flags) {
    if (m_clients.isEmpty()) return;

    const QByteArray frame = packData(type, payload, flags);
    const bool isKeyFrame = (flags & FLAG_KEY_FRAME) != 0;

    for (QTcpSocket* client : std::as_const(m_clients)) {
        if (client->state() != QAbstractSocket::ConnectedState) continue;

        if (type == PacketType::VIDEO_FRAME && !isKeyFrame &&
            client->bytesToWrite() > 350 * 1024) {
            continue;
        }
        client->write(frame);
        client->flush();
    }
}

void NetServer::sendTo(QTcpSocket* client, PacketType type, const QByteArray& payload, uint8_t flags) {
    if (!client || client->state() != QAbstractSocket::ConnectedState) return;
    client->write(packData(type, payload, flags));
}

void NetServer::onNewConnection() {
    while (m_server->hasPendingConnections()) {
        QTcpSocket* client = m_server->nextPendingConnection();
        client->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        client->setSocketOption(QAbstractSocket::SendBufferSizeSocketOption, 512 * 1024);
        m_clients.append(client);
        m_recvBuffers.insert(client, QByteArray());

        connect(client, &QTcpSocket::readyRead, this, &NetServer::onClientReadyRead);
        connect(client, &QTcpSocket::disconnected, this, &NetServer::onClientDisconnected);

        emit clientConnected(client->peerAddress().toString());
    }
}

void NetServer::onClientReadyRead() {
    auto* client = qobject_cast<QTcpSocket*>(sender());
    if (!client) return;

    QByteArray& buf = m_recvBuffers[client];
    buf.append(client->readAll());

    while (buf.size() >= static_cast<qsizetype>(sizeof(PacketHeader))) {
        PacketHeader header{};
        std::memcpy(&header, buf.constData(), sizeof(PacketHeader));

        if (header.magic != PACKET_MAGIC || header.payloadLen > MAX_PACKET_SIZE) {
            buf.clear();
            client->disconnectFromHost();
            return;
        }

        const qsizetype totalSize =
            static_cast<qsizetype>(sizeof(PacketHeader)) + static_cast<qsizetype>(header.payloadLen);
        if (buf.size() < totalSize) {
            break;
        }

        QByteArray payload = buf.mid(static_cast<qsizetype>(sizeof(PacketHeader)),
                                     static_cast<qsizetype>(header.payloadLen));
        buf.remove(0, totalSize);
        emit packetReceived(client, header, payload);
    }
}

void NetServer::onClientDisconnected() {
    auto* client = qobject_cast<QTcpSocket*>(sender());
    if (!client) return;

    const QString ip = client->peerAddress().toString();
    m_clients.removeOne(client);
    m_recvBuffers.remove(client);
    client->deleteLater();

    emit clientDisconnected(ip);
}