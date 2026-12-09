#include "connect_dialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>

ConnectDialog::ConnectDialog(IpHistory* history, QWidget* parent)
    : QDialog(parent)
    , m_history(history) {
    setWindowTitle(QStringLiteral("连接发送端 (LAN 直连)"));
    setMinimumWidth(420);

    auto* mainLayout = new QVBoxLayout(this);
    auto* formLayout = new QFormLayout();

    m_historyCombo = new QComboBox(this);
    m_deleteBtn = new QPushButton(QStringLiteral("删除选中"), this);
    m_clearBtn = new QPushButton(QStringLiteral("清空"), this);

    auto* historyRow = new QHBoxLayout();
    historyRow->addWidget(m_historyCombo, 1);
    historyRow->addWidget(m_deleteBtn);
    historyRow->addWidget(m_clearBtn);
    formLayout->addRow(QStringLiteral("历史记录:"), historyRow);

    m_ipEdit = new QLineEdit(this);
    m_ipEdit->setPlaceholderText(QStringLiteral("例如 192.168.0.123 或 127.0.0.1"));
    formLayout->addRow(QStringLiteral("主机 IP:"), m_ipEdit);

    m_portSpin = new QSpinBox(this);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(DEFAULT_STREAM_PORT);
    formLayout->addRow(QStringLiteral("端口:"), m_portSpin);

    mainLayout->addLayout(formLayout);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    mainLayout->addWidget(m_statusLabel);

    auto* btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    m_connectBtn = new QPushButton(QStringLiteral("连接"), this);
    m_connectBtn->setDefault(true);
    btnLayout->addWidget(m_connectBtn);
    mainLayout->addLayout(btnLayout);

    connect(m_historyCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConnectDialog::onHistorySelected);
    connect(m_deleteBtn, &QPushButton::clicked, this, &ConnectDialog::onDeleteSelectedHistory);
    connect(m_clearBtn, &QPushButton::clicked, this, &ConnectDialog::onClearHistory);
    connect(m_connectBtn, &QPushButton::clicked, this, &ConnectDialog::onConnectClicked);

    if (m_history) {
        connect(m_history, &IpHistory::historyChanged, this, &ConnectDialog::refreshHistoryCombo);
    }

    refreshHistoryCombo();
    if (m_history && !m_history->lastUsedEntry().isEmpty()) {
        HostEndpoint ep;
        if (IpHistory::parseEntry(m_history->lastUsedEntry(), ep)) {
            m_ipEdit->setText(ep.ip);
            m_portSpin->setValue(ep.port);
        }
    }
}

QString ConnectDialog::targetIp() const {
    return m_ipEdit->text().trimmed();
}

uint16_t ConnectDialog::targetPort() const {
    return static_cast<uint16_t>(m_portSpin->value());
}

void ConnectDialog::setStatusText(const QString& text, bool isError) {
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(isError ? QStringLiteral("color: #d9534f;")
                                           : QStringLiteral("color: #2e7d32;"));
}

void ConnectDialog::refreshHistoryCombo() {
    m_historyCombo->blockSignals(true);
    m_historyCombo->clear();
    if (m_history) {
        m_historyCombo->addItems(m_history->entries());
    }
    m_historyCombo->blockSignals(false);

    const bool hasItems = m_historyCombo->count() > 0;
    m_deleteBtn->setEnabled(hasItems);
    m_clearBtn->setEnabled(hasItems);
}

void ConnectDialog::onHistorySelected(int index) {
    if (index < 0) return;
    const QString entry = m_historyCombo->itemText(index);
    HostEndpoint ep;
    if (IpHistory::parseEntry(entry, ep)) {
        m_ipEdit->setText(ep.ip);
        m_portSpin->setValue(ep.port);
    }
}

void ConnectDialog::onDeleteSelectedHistory() {
    if (!m_history || m_historyCombo->count() <= 0) return;
    m_history->removeEntry(m_historyCombo->currentText());
}

void ConnectDialog::onClearHistory() {
    if (!m_history) return;
    m_history->clear();
}

void ConnectDialog::onConnectClicked() {
    const QString ip = targetIp();
    if (ip.isEmpty()) {
        setStatusText(QStringLiteral("请输入有效的主机 IP 地址。"), true);
        return;
    }
    setStatusText(QStringLiteral("正在连接 %1:%2 ...").arg(ip).arg(targetPort()), false);
    emit connectRequested(ip, targetPort());
}