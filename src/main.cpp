#include "mainwindow.h"
#include <QApplication>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("Вектор — Практика 6");
    installTheme();
    MainWindow window;
    window.show();
    window.startDemo(); // Открывает только приём UDP. Эмулятор запускает оператор.
    return app.exec();
}
