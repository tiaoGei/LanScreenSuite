#pragma once
#include <QVector>
#include <QString>
#include <QtGlobal>

struct WindowInfo {
    quint32 windowId = 0;
    QString title;
    QString ownerName;
};

QVector<WindowInfo> enumerateMacWindows();