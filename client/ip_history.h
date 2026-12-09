#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <cstdint>
#include "protocol.h"

struct HostEndpoint {
    QString ip;
    uint16_t port = DEFAULT_STREAM_PORT;
};

class IpHistory : public QObject {
    Q_OBJECT
public:
    explicit IpHistory(QObject* parent = nullptr, int maxCount = 20);

    void recordSuccess(const QString& ip, uint16_t port = DEFAULT_STREAM_PORT);
    void removeEntry(const QString& entry);
    void clear();

    QStringList entries() const; // 格式如 "192.168.0.123:29500"
    QString lastUsedEntry() const;
    static bool parseEntry(const QString& entry, HostEndpoint& outEndpoint);

signals:
    void historyChanged();

private:
    void load();
    void save() const;

    int m_maxCount = 20;
    QStringList m_entries;
};