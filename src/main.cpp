#include "app/MainWindow.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QSettings>
#include <QString>
#include <QTextStream>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("winampsharp"));
    QApplication::setApplicationDisplayName(QStringLiteral("WinAmp#"));
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setOrganizationName(QStringLiteral("WinAmpSharp"));

    const QString settingsDirectory = QString::fromLocal8Bit(qgetenv("WINAMPSHARP_SETTINGS_DIR"));
    if (!settingsDirectory.isEmpty()) {
        QDir().mkpath(settingsDirectory);
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory);
    }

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
