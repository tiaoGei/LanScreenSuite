#include <QApplication>
#include "host_window.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    HostWindow win;
    win.show();
    return app.exec();
}