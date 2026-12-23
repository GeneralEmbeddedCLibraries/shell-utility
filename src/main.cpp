// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      main.cpp
*@brief     Application entry point
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup MAIN
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "MainWindow.h"
#include "GuiCommon.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QProcess>
#include <QStandardPaths>

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Read a text file and return its entire content as a string
*
* @param[in]    path    - Path to the text file (Qt resource path or file-system)
* @return       File content as QString, empty string if the file cannot be opened
*/
////////////////////////////////////////////////////////////////////////////////
QString readTextFile(QString path)
{
    QFile file( path );

    if ( file.open(QIODevice::ReadOnly | QIODevice::Text ))
    {
        QTextStream in( &file );
        return in.readAll();
    }

    return "";
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Register the embedded brand font and make it the application font
*
*           Only the faces in use: Regular, Italic and Bold. Characters
*           Montserrat lacks fall back to Calibri and Segoe UI Symbol first, so
*           Windows does not search all fonts for them. The Windows fonts
*           the pages name have substitutes for Linux.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
static void loadFonts(void)
{
    const char *faces[] = { "Montserrat-Regular.ttf", "Montserrat-Italic.ttf", "Montserrat-Bold.ttf" };

    for (const char *face : faces)
    {
        if (QFontDatabase::addApplicationFont( QString( ":/fonts/Montserrat/" ) + face ) < 0)
            qWarning( "Font %s not loaded", face );
    }

    QFont::insertSubstitutions( GUICOMMON_FONT_FAMILY, { "Calibri", "Segoe UI Symbol", "DejaVu Sans" });
    QFont::insertSubstitutions( "Segoe UI Symbol", { "DejaVu Sans", "Noto Sans Symbols2" });
    QFont::insertSubstitutions( "Consolas", { "Ubuntu Mono", "Ubuntu Sans Mono", "DejaVu Sans Mono", "monospace" });

    // Only the family: the default size stays (Montserrat is larger than the
    // system font, so the stylesheet sizes are 85 % of the Calibri ones)
    QFont font = QApplication::font();
    font.setFamily( GUICOMMON_FONT_FAMILY );
    QApplication::setFont( font );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Linux: put the AppImage into the application menu and on the desktop
*
*           An AppImage is a single file without an installer, so the tool does
*           at start what install.ps1 does on Windows. The dock takes the icon
*           from the menu entry (StartupWMClass). The entry follows the AppImage
*           when it is moved. The desktop icon is created only together with
*           the first menu entry, so it stays away once the user deletes it.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
#ifdef Q_OS_LINUX
static void installDesktopEntry(void)
{
    const QString appImage = qEnvironmentVariable( "APPIMAGE" );
    const QString dataDir  = QStandardPaths::writableLocation( QStandardPaths::GenericDataLocation );

    if ( appImage.isEmpty() || dataDir.isEmpty())
    {
        return;
    }

    const QString menuDir  = dataDir + "/applications";
    const QString iconDir  = dataDir + "/icons/hicolor/256x256/apps";
    const QString menuFile = menuDir + "/shell-utility.desktop";
    const QString iconFile = iconDir + "/shell-utility.png";

    // Quoted as the desktop entry specification asks for: once for the
    // argument, the backslashes once more for the string value
    QString exec = appImage;
    exec.replace( "\\", "\\\\" ).replace( "\"", "\\\"" ).replace( "`", "\\`" ).replace( "$", "\\$" );
    exec.replace( "\\", "\\\\" ).replace( "%", "%%" );

    const QString entry = "[Desktop Entry]\n"
                          "Type=Application\n"
                          "Name=Shell utility\n"
                          "Comment=Serial shell, parameters and plots for embedded devices\n"
                          "Exec=\"" + exec + "\"\n"
                          "Icon=" + iconFile + "\n"
                          "Categories=Development;Electronics;\n"
                          "Terminal=false\n"
                          "StartupWMClass=Shell_Utility\n";

    const bool isFirst = !QFile::exists( menuFile );

    if ( !isFirst && ( readTextFile( menuFile ) == entry ) && QFile::exists( iconFile ))
    {
        return;
    }

    QDir().mkpath( menuDir );
    QDir().mkpath( iconDir );

    // A copy of a resource is read-only, which would block the next copy
    QFile::remove( iconFile );
    QFile::copy( ":/icons/app_icon.png", iconFile );
    QFile::setPermissions( iconFile, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther );

    const QString desktopFile = QStandardPaths::writableLocation( QStandardPaths::DesktopLocation ) + "/shell-utility.desktop";
    QStringList   targets     = { menuFile };

    // An existing desktop icon follows a moved AppImage too
    if ( isFirst || QFile::exists( desktopFile ))
    {
        targets << desktopFile;
    }

    for ( const QString &target : targets )
    {
        QFile file( target );

        if ( file.open( QIODevice::WriteOnly | QIODevice::Text ))
        {
            file.write( entry.toUtf8());
            file.close();
            file.setPermissions( file.permissions() | QFile::ExeOwner );
        }
    }

    // Ubuntu starts a desktop icon only when it is marked as trusted
    if ( QFile::exists( desktopFile ))
    {
        QProcess::startDetached( "gio", { "set", desktopFile, "metadata::trusted", "true" });
    }
}
#endif

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Application entry point
*
*           Creates the QApplication, loads the CSS stylesheet from the Qt
*           resource file, then shows the main window maximised.
*
* @param[in]    argc    - Number of command-line arguments
* @param[in]    argv    - Command-line argument array
* @return       Application exit code
*/
////////////////////////////////////////////////////////////////////////////////
int main(int argc, char *argv[])
{
#ifdef Q_OS_LINUX
    // Wayland does not let a program place its windows, so the saved positions
    // of the main and pop-out windows need X11 (XWayland)
    if ( qEnvironmentVariableIsEmpty( "QT_QPA_PLATFORM" ) && !qEnvironmentVariableIsEmpty( "DISPLAY" ))
    {
        qputenv( "QT_QPA_PLATFORM", "xcb" );
    }
#endif

    QApplication a(argc, argv);

#ifdef Q_OS_LINUX
    installDesktopEntry();
#endif

    // Before any widget: fonts are resolved when widgets are built
    loadFonts();

    MainWindow w;

    // Read CSS file content
    QString css = readTextFile( ":/styles/style.css" );

    // Apply stylesheet when present
    if ( css.length() > 0 )
    {
        a.setStyleSheet( css );
    }

    // Setup icon
    w.setWindowIcon(QIcon( ":/icons/app_icon.png"));

    // Size and position of the last session, maximized the first time
    w.showRestored();

    return a.exec();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
