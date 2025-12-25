#include "keysimulator.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    KeySimulator w;
    w.show();
    return a.exec();
}
