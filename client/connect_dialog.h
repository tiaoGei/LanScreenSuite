#pragma once
#include <QDialog>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QLabel>
#include "ip_history.h"

class ConnectDialog : public QDialog {
    Q_OBJECT
public:
    explicit ConnectDialog(IpHistory* history, QWidget* parent = nullptr);

    QString targetIp() const;
    uint16_t targetPort() const;
    void setStatusText(const QString& text, bool isError = false);

signals:
    void connectRequested(const QString& ip, uint16_t port);

private slots:
    void onHistorySelected(int index);
    void onDeleteSelectedHistory();
    void onClearHistory();
    void onConnectClicked();

private:
    void refreshHistoryCombo();

    IpHistory* m_history = nullptr;
    QComboBox* m_historyCombo = nullptr;
    QLineEdit* m_ipEdit = nullptr;
    QSpinBox* m_portSpin = nullptr;
    QPushButton* m_deleteBtn = nullptr;
    QPushButton* m_clearBtn = nullptr;
    QPushButton* m_connectBtn = nullptr;
    QLabel* m_statusLabel = nullptr;
};