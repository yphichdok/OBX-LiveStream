#include <QApplication>
#include <QDebug>
#include <QSurfaceFormat>
#include "ui/MainWindow.h"
#include "ui/AppStyle.h"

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
    app.setStyleSheet(UI::getApplicationStyleSheet());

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
    
    // Create and show main window
    UI::MainWindow mainWindow;
    mainWindow.show();
    
    qDebug() << "Application started";
    
    return app.exec();
}
