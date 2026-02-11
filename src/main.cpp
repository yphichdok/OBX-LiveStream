#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QLockFile>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QSettings>
#include <QTranslator>
#include <QLocale>
#include <QScreen>
#include "ui/MainWindow.h"
#include "ui/AppStyle.h"
#include "ui/SplashScreen.h"

int main(int argc, char* argv[]) {
    // Set application metadata
    QApplication::setApplicationName("OBX LIVESTREAM");
    QApplication::setApplicationVersion("1.0.0");
    QApplication::setOrganizationName("OBXLivestream");

    // Set OpenGL format
    QSurfaceFormat format;
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(format);

    // Create application
    QApplication app(argc, argv);

    // Enforce single-instance app behavior per user session.
    QString lockDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    if (lockDir.isEmpty()) {
        lockDir = QDir::tempPath();
    }
    QDir().mkpath(lockDir);
    const QString lockPath = QDir(lockDir).filePath("obx_livestream_single_instance.lock");
    QLockFile instanceLock(lockPath);
    instanceLock.setStaleLockTime(0); // Keep valid while process is alive.
    if (!instanceLock.tryLock(100)) {
        qWarning() << "OBX LIVESTREAM is already running. Exiting second instance.";
        return 0;
    }

    // Load translations for internationalization (i18n)
    QTranslator translator;
    QString locale = QLocale::system().name();
    QStringList transPaths;
    transPaths << QCoreApplication::applicationDirPath() + "/../translations";
    transPaths << QCoreApplication::applicationDirPath() + "/translations";
    transPaths << QStringLiteral(":/translations");
    for (const QString& tp : transPaths) {
        if (translator.load("obx_" + locale, tp) || translator.load("obx_" + locale.left(2), tp)) {
            app.installTranslator(&translator);
            qDebug() << "Loaded translation for locale:" << locale;
            break;
        }
    }

    QString themeId = QSettings().value("General/theme", "default").toString();
    app.setStyleSheet(UI::getApplicationStyleSheet(themeId));

    qDebug() << "OBX LIVESTREAM v1.0.0";
    qDebug() << "Qt version:" << QT_VERSION_STR;
    qDebug() << "Platform:" 
#ifdef PLATFORM_MACOS
             << "macOS"
#elif defined(PLATFORM_WINDOWS)
             << "Windows"
#elif defined(PLATFORM_LINUX)
             << "Linux"
#else
             << "Unknown"
#endif
             ;

    // Splash screen during startup
    UI::SplashScreen splash;
    splash.setMessage("Loading OBX LIVESTREAM...");
    splash.show();
    app.processEvents();

    splash.setProgress(15);
    splash.setMessage("Initializing core components...");
    app.processEvents();

    splash.setProgress(40);
    UI::MainWindow mainWindow;
    splash.setProgress(75);
    splash.setMessage("Preparing studio environment...");
    app.processEvents();

    splash.setProgress(100);
    splash.setMessage("Ready");
    splash.finish(&mainWindow);
    mainWindow.show();

    qDebug() << "Application started";

    return app.exec();
}
