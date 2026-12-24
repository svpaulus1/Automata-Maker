#include "mainwindow.h"
#include "theme.h"

#include <QApplication>

int main(int argc, char * argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName("Automata Maker");              // where the settings are stored
    app.setApplicationName("Automata Maker");
    theme::apply(app);
    MainWindow window;
    window.show();
    if (app.arguments().size() > 1) window.openPath(app.arguments().at(1));
    return app.exec();
}
