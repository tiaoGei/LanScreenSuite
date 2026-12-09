#pragma once
#include <QObject>
#include <QTcpSocket>
#include <QTimer>
#include <QByteArray>
#include "protocol.h"

class NetClient : public QObject {
    Q_OBJECT
public:
    explicit NetClient(QObject* parent = nullptr);
    ~NetClient() override;

    void connectToHost(const QString& ip, uint16_t port = DEFAULT_STREAM_PORT);
    void disconnectFromHost();
    bool isConnected() const;

    void sendPacket(PacketType type, const QByteArray& payload = QByteArray(), uint8_t flags = FLAG_NONE);

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString& msg);
    void packetReceived(const PacketHeader& header, const QByteArray& payload);

private slots:
    void onReadyRead();
    void onSocketConnected();
    void onSocketDisconnected();
    void onReconnectTimer();

private:
    QTcpSocket* m_socket = nullptr;
    QByteArray m_buffer;
    QTimer* m_reconnectTimer = nullptr;
    QString m_targetIp;
    uint16_t m_targetPort = DEFAULT_STREAM_PORT;
    bool m_autoReconnect = false;
};