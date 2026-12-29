#include "app/MainWindow.hpp"

#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QString>
#include <QTextStream>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("winampsharp"));
    QApplication::setApplicationDisplayName(QStringLiteral("WinAmp#"));
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setOrganizationName(QStringLiteral("WinAmpSharp"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/winampsharp.svg")));
    QApplication::setStyle(QStringLiteral("Fusion"));

    QFile styleFile(QStringLiteral(":/styles/default.qss"));
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream stream(&styleFile);
        application.setStyleSheet(stream.readAll());
    }

    MainWindow window;
    window.show();
    return QApplication::exec();
}
