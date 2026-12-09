#pragma once
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>
#include <QHash>
#include <QByteArray>
#include "protocol.h"

class NetServer : public QObject {
    Q_OBJECT
public:
    explicit NetServer(QObject* parent = nullptr);
    ~NetServer() override;

    bool start(uint16_t port = DEFAULT_STREAM_PORT);
    void stop();
    int clientCount() const { return m_clients.size(); }
    qint64 maxPendingBytes() const;

    void broadcast(PacketType type, const QByteArray& payload, uint8_t flags = FLAG_NONE);
    void sendTo(QTcpSocket* client, PacketType type, const QByteArray& payload, uint8_t flags = FLAG_NONE);

signals:
    void clientConnected(const QString& ip);
    void clientDisconnected(const QString& ip);
    void packetReceived(QTcpSocket* client, const PacketHeader& header, const QByteArray& payload);

private slots:
    void onNewConnection();
    void onClientReadyRead();
    void onClientDisconnected();

private:
    QByteArray packData(PacketType type, const QByteArray& payload, uint8_t flags) const;

    QTcpServer* m_server = nullptr;
    QList<QTcpSocket*> m_clients;
    QHash<QTcpSocket*, QByteArray> m_recvBuffers;
};