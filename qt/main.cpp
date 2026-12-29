#include "PackageView.h"
#include <QApplication>
#include <QDir>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const auto name = QCoreApplication::applicationName();
    const auto command = name.startsWith("testpipe") ? "/testpipe" : "/dashboard";
    auto program = QCoreApplication::applicationDirPath() + command;
#ifdef Q_OS_WIN
    program += ".exe";
#endif
    PackageView view(program, QDir::currentPath(), app.arguments().value(1));
    view.show();
    return app.exec();
}
