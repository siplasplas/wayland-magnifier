#include <QApplication>
#include "WaylandMagnifierWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    WaylandMagnifierWindow window;
    window.show();

    return app.exec();
}
