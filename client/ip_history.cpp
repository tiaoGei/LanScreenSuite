#include "ip_history.h"
#include <QSettings>

namespace {
constexpr const char* kOrgName = "LanScreenSuite";
constexpr const char* kAppName = "Client";
constexpr const char* kHistoryKey = "ipHistory/entries";
} // namespace

IpHistory::IpHistory(QObject* parent, int maxCount)
    : QObject(parent)
    , m_maxCount(maxCount > 0 ? maxCount : 20) {
    load();
}

void IpHistory::load() {
    QSettings settings(kOrgName, kAppName);
    m_entries = settings.value(kHistoryKey).toStringList();
    m_entries.removeAll(QString());
    if (m_entries.size() > m_maxCount) {
        m_entries = m_entries.mid(0, m_maxCount);
    }
}

void IpHistory::save() const {
    QSettings settings(kOrgName, kAppName);
    settings.setValue(kHistoryKey, m_entries);
}

void IpHistory::recordSuccess(const QString& ip, uint16_t port) {
    const QString trimmedIp = ip.trimmed();
    if (trimmedIp.isEmpty()) return;

    const uint16_t validPort = (port == 0) ? DEFAULT_STREAM_PORT : port;
    const QString formatted = QStringLiteral("%1:%2").arg(trimmedIp).arg(validPort);

    m_entries.removeAll(formatted);
    m_entries.prepend(formatted);

    if (m_entries.size() > m_maxCount) {
        m_entries = m_entries.mid(0, m_maxCount);
    }

    save();
    emit historyChanged();
}

void IpHistory::removeEntry(const QString& entry) {
    if (m_entries.removeOne(entry)) {
        save();
        emit historyChanged();
    }
}

void IpHistory::clear() {
    if (m_entries.isEmpty()) return;
    m_entries.clear();
    save();
    emit historyChanged();
}

QStringList IpHistory::entries() const {
    return m_entries;
}

QString IpHistory::lastUsedEntry() const {
    return m_entries.isEmpty() ? QString() : m_entries.first();
}

bool IpHistory::parseEntry(const QString& entry, HostEndpoint& outEndpoint) {
    const QString s = entry.trimmed();
    if (s.isEmpty()) return false;

    const int colonIdx = s.lastIndexOf(QLatin1Char(':'));
    if (colonIdx <= 0) {
        outEndpoint.ip = s;
        outEndpoint.port = DEFAULT_STREAM_PORT;
        return true;
    }

    bool ok = false;
    const int portVal = s.mid(colonIdx + 1).toInt(&ok);
    if (!ok || portVal <= 0 || portVal > 65535) {
        return false;
    }

    outEndpoint.ip = s.left(colonIdx).trimmed();
    outEndpoint.port = static_cast<uint16_t>(portVal);
    return !outEndpoint.ip.isEmpty();
}