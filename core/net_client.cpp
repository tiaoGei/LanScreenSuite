#include "net_client.h"
#include <QDateTime>
#include <cstring>

NetClient::NetClient(QObject* parent) : QObject(parent) {
    m_socket = new QTcpSocket(this);
    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setInterval(2000);

    connect(m_socket, &QTcpSocket::connected, this, &NetClient::onSocketConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &NetClient::onSocketDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &NetClient::onReadyRead);
    connect(m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(m_socket->errorString());
    });
    connect(m_reconnectTimer, &QTimer::timeout, this, &NetClient::onReconnectTimer);
}

NetClient::~NetClient() {
    disconnectFromHost();
}

void NetClient::connectToHost(const QString& ip, uint16_t port) {
    m_targetIp = ip;
    m_targetPort = port;
    m_autoReconnect = true;
    m_buffer.clear();

    m_socket->abort();
    m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    m_socket->connectToHost(m_targetIp, m_targetPort);
}

void NetClient::disconnectFromHost() {
    m_autoReconnect = false;
    m_reconnectTimer->stop();
    m_socket->abort();
    m_buffer.clear();
}

bool NetClient::isConnected() const {
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

void NetClient::sendPacket(PacketType type, const QByteArray& payload, uint8_t flags) {
    if (!isConnected()) return;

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
    m_socket->write(packet);
}

void NetClient::onSocketConnected() {
    m_reconnectTimer->stop();
    emit connected();
}

void NetClient::onSocketDisconnected() {
    m_buffer.clear();
    emit disconnected();
    if (m_autoReconnect && !m_reconnectTimer->isActive()) {
        m_reconnectTimer->start();
    }
}

void NetClient::onReconnectTimer() {
    if (m_autoReconnect && m_socket->state() == QAbstractSocket::UnconnectedState) {
        m_socket->connectToHost(m_targetIp, m_targetPort);
    }
}

void NetClient::onReadyRead() {
    m_buffer.append(m_socket->readAll());

    while (m_buffer.size() >= static_cast<qsizetype>(sizeof(PacketHeader))) {
        PacketHeader header{};
        std::memcpy(&header, m_buffer.constData(), sizeof(PacketHeader));

        if (header.magic != PACKET_MAGIC || header.payloadLen > MAX_PACKET_SIZE) {
            m_buffer.clear();
            m_socket->abort();
            return;
        }

        const qsizetype totalSize =
            static_cast<qsizetype>(sizeof(PacketHeader)) + static_cast<qsizetype>(header.payloadLen);
        if (m_buffer.size() < totalSize) {
            break;
        }

        QByteArray payload = m_buffer.mid(static_cast<qsizetype>(sizeof(PacketHeader)),
                                     static_cast<qsizetype>(header.payloadLen));
        m_buffer.remove(0, totalSize);
        emit packetReceived(header, payload);
    }
}