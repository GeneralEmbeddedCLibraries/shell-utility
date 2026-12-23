// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      AppUpdater.cpp
*@brief     Online update of the application from the GitHub releases
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup APPUPDATER
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "AppUpdater.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcessEnvironment>
#include <QVersionNumber>

#include <cstdio>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// latest.json of the newest release (APP_UPDATE_URL is set in CMakeLists.txt).
// It names one file per system; the files lie next to it.
#define APPUPDATER_MANIFEST_URL     ( APP_UPDATE_URL )

// This system in latest.json
#ifdef Q_OS_WIN
#define APPUPDATER_PLATFORM         ( "windows" )
#else
#define APPUPDATER_PLATFORM         ( "linux" )
#endif

// No data for this long aborts a request
#define APPUPDATER_TIMEOUT_MS       ( 30000 )

// Installed copy, as placed by scripts/install.ps1
#define APPUPDATER_INSTALL_DIR      ( "Programs/Shell utility" )

// Windows CreateProcess flag: no console window for powershell
#define APPUPDATER_CREATE_NO_WINDOW ( 0x08000000 )

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

#ifdef Q_OS_WIN
////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Run powershell without a console window
*
* @param[in]    process - Process to start
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
static void AppUpdater_HideWindow(QProcess &process)
{
    process.setCreateProcessArgumentsModifier( []( QProcess::CreateProcessArguments *args )
    {
        args->flags |= APPUPDATER_CREATE_NO_WINDOW;
    });
}
#else
////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    AppImage file this process runs from (set by its runtime)
*
* @return   Path, empty when not started as an AppImage
*/
////////////////////////////////////////////////////////////////////////////////
static QString AppUpdater_AppImagePath(void)
{
    return qEnvironmentVariable( "APPIMAGE" );
}
#endif

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    AppUpdater Constructor
*
* @param[in]    parent  - Parent object
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
AppUpdater::AppUpdater(QObject *parent)
    : QObject(parent)
{
    // Company networks may need the proxy settings of the system
    QNetworkProxyFactory::setUseSystemConfiguration( true );
    m_network.setTransferTimeout( APPUPDATER_TIMEOUT_MS );

#ifdef Q_OS_WIN
    AppUpdater_HideWindow( m_unpack );
#endif
    connect( &m_unpack, &QProcess::finished, this, &AppUpdater::unpackProcessFinished );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    This copy can replace itself
*
*           Windows: only the installed copy (scripts/install.ps1); a build or
*           an unzipped release is not replaced by the installer.
*           Linux: an AppImage in a folder the user may write to.
*
* @return   true when an update can be installed over this copy
*/
////////////////////////////////////////////////////////////////////////////////
bool AppUpdater::isInstalled(void)
{
#ifdef Q_OS_WIN
    const QString installBin = QDir::cleanPath( qEnvironmentVariable( "LOCALAPPDATA" ) + "/" + APPUPDATER_INSTALL_DIR + "/bin" );
    const QString appDir     = QDir::cleanPath( QCoreApplication::applicationDirPath());

    return 0 == appDir.compare( installBin, Qt::CaseInsensitive );
#else
    const QString appImage = AppUpdater_AppImagePath();

    return !appImage.isEmpty() && QFileInfo( QFileInfo( appImage ).absolutePath()).isWritable();
#endif
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    This copy comes from the Ubuntu package (scripts/build_deb.sh)
*
* @return   true when apt updates it
*/
////////////////////////////////////////////////////////////////////////////////
bool AppUpdater::isAptPackage(void)
{
#ifdef Q_OS_LINUX
    return QCoreApplication::applicationDirPath() == "/opt/shell-utility/bin";
#else
    return false;
#endif
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Folder for the downloaded and unpacked release
*
* @return   %TEMP%\Shell_Utility_update
*/
////////////////////////////////////////////////////////////////////////////////
QString AppUpdater::workDir(void)
{
    return QDir( QDir::tempPath()).filePath( "Shell_Utility_update" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Read latest.json, result in checkFinished
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AppUpdater::check(void)
{
    if ( m_reply ) m_reply->abort();

    QNetworkRequest request( QUrl( APPUPDATER_MANIFEST_URL ));
    request.setAttribute( QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork );
    request.setRawHeader( "Cache-Control", "no-cache" );

    m_reply = m_network.get( request );
    connect( m_reply, &QNetworkReply::finished, this, &AppUpdater::checkReplyFinished );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    latest.json received
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AppUpdater::checkReplyFinished(void)
{
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    reply->deleteLater();

    m_available = false;

    if ( QNetworkReply::OperationCanceledError == reply->error()) return;

    if ( QNetworkReply::NoError != reply->error())
    {
        // No release published yet
        if ( 404 == reply->attribute( QNetworkRequest::HttpStatusCodeAttribute ).toInt())
        {
            emit checkFinished( "No release is published yet." );
        }
        else
        {
            emit checkFinished( reply->errorString());
        }
        return;
    }

    QByteArray data = reply->readAll();

    // Windows PowerShell writes UTF-8 with a BOM
    if ( data.startsWith( "\xEF\xBB\xBF" )) data.remove( 0, 3 );

    QJsonParseError parseError;
    const QJsonObject json = QJsonDocument::fromJson( data, &parseError ).object();

    Release release;
    release.version = json.value( "version" ).toString();
    release.date    = json.value( "date" ).toString();
    release.notes   = json.value( "notes" ).toString();

    // File for this system. Its name is resolved against the asked address:
    // GitHub redirects to a storage server, so reply->url() is another folder
    const QJsonObject file = json.value( "files" ).toObject().value( APPUPDATER_PLATFORM ).toObject();
    release.url     = QUrl( APPUPDATER_MANIFEST_URL ).resolved( QUrl( file.value( "url" ).toString()));
    release.sha256  = file.value( "sha256" ).toString().toLower().toLatin1();
    release.size    = static_cast<qint64>( file.value( "size" ).toDouble());

    const QVersionNumber latest = QVersionNumber::fromString( release.version );

    if (( QJsonParseError::NoError != parseError.error ) || latest.isNull()
        || file.value( "url" ).toString().isEmpty() || ( 64 != release.sha256.size()))
    {
        emit checkFinished( "The update information is not valid." );
        return;
    }

    m_release   = release;
    m_available = ( latest > QVersionNumber::fromString( APP_VERSION ));

    emit checkFinished( QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Download the release file of the last check, result in downloadFinished
*
*           The hash is computed while the file is written.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AppUpdater::download(void)
{
    if ( m_reply ) m_reply->abort();

    // Fresh folder, an earlier update may have left files
    QDir dir( workDir());
    dir.removeRecursively();

    if ( !dir.mkpath( "." ))
    {
        emit downloadFinished( "Creating " + workDir() + " failed." );
        return;
    }

#ifdef Q_OS_WIN
    m_file.setFileName( dir.filePath( QFileInfo( m_release.url.path()).fileName()));
#else
    // Next to the running AppImage, so replacing it is one rename
    m_file.setFileName( AppUpdater_AppImagePath() + ".new" );
#endif
    if ( !m_file.open( QIODevice::WriteOnly ))
    {
        emit downloadFinished( "Creating the download file failed: " + m_file.errorString());
        return;
    }

    m_hash.reset();

    m_reply = m_network.get( QNetworkRequest( m_release.url ));

    connect( m_reply, &QNetworkReply::readyRead, this, [this]()
    {
        const QByteArray chunk = m_reply->readAll();
        m_file.write( chunk );
        m_hash.addData( chunk );
    });
    connect( m_reply, &QNetworkReply::downloadProgress, this, [this]( qint64 received, qint64 total )
    {
        emit downloadProgress( received, ( total > 0 ) ? total : m_release.size );
    });
    connect( m_reply, &QNetworkReply::finished, this, &AppUpdater::downloadReplyFinished );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Release file received: check its SHA-256
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AppUpdater::downloadReplyFinished(void)
{
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    reply->deleteLater();

    // Rest of the data (readyRead is not emitted for it after finished)
    const QByteArray rest = reply->readAll();
    m_file.write( rest );
    m_hash.addData( rest );
    m_file.close();

    if ( QNetworkReply::OperationCanceledError == reply->error())
    {
        m_file.remove();
        emit downloadFinished( "Cancelled." );
        return;
    }

    if ( QNetworkReply::NoError != reply->error())
    {
        m_file.remove();
        emit downloadFinished( "Download failed: " + reply->errorString());
        return;
    }

    if ( m_hash.result().toHex() != m_release.sha256 )
    {
        m_file.remove();
        emit downloadFinished( "The downloaded file is damaged (SHA-256 does not match)." );
        return;
    }

    emit downloadFinished( QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Abort a check or download in progress
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AppUpdater::cancel(void)
{
    if ( m_reply ) m_reply->abort();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Prepare the downloaded file, result in unpackFinished
*
*           Windows: unpack the zip (PowerShell). Linux: make the AppImage
*           executable.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AppUpdater::unpack(void)
{
#ifdef Q_OS_WIN
    const QString target = QDir( workDir()).filePath( "package" );
    auto quoted = []( QString path ) { return "'" + QDir::toNativeSeparators( path ).replace( "'", "''" ) + "'"; };

    m_unpack.start( "powershell.exe", { "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command",
                                        QString( "Expand-Archive -LiteralPath %1 -DestinationPath %2 -Force" )
                                            .arg( quoted( m_file.fileName()), quoted( target )) });
#else
    // An AppImage is one file: only make it executable
    const bool ok = m_file.setPermissions( m_file.permissions() | QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther );

    if ( !ok ) m_file.remove();
    emit unpackFinished( ok ? QString() : QString( "Making the new version executable failed." ));
#endif
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Unpacking finished: find the release folder with install.ps1
*
* @param[in]    exitCode    - PowerShell exit code
* @param[in]    status      - Exit status
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void AppUpdater::unpackProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    if (( QProcess::NormalExit != status ) || ( 0 != exitCode ))
    {
        emit unpackFinished( "Unpacking the release failed: " + QString::fromLocal8Bit( m_unpack.readAllStandardError()).trimmed());
        return;
    }

    // The zip holds one folder, Shell_Utility-v<version>
    m_packageDir.clear();
    QDirIterator it( QDir( workDir()).filePath( "package" ), { "install.ps1" }, QDir::Files, QDirIterator::Subdirectories );
    if ( it.hasNext()) m_packageDir = QFileInfo( it.next()).absolutePath();

    emit unpackFinished( m_packageDir.isEmpty() ? "The release has no install.ps1." : QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Install the prepared update and start it
*
*           Linux: the new AppImage replaces the running one and is started.
*           Windows: update.ps1 (from the resources) waits for this process to exit,
*           runs the release's install.ps1 and starts the new version.
*
* @param[out]   error   - Reason when it could not be started
* @return       true when started; the application must quit now
*/
////////////////////////////////////////////////////////////////////////////////
bool AppUpdater::startInstall(QString *error)
{
#ifdef Q_OS_WIN
    const QString script = QDir( workDir()).filePath( "update.ps1" );

    QFile::remove( script );
    if ( !QFile::copy( ":/update.ps1", script ))
    {
        *error = "Writing the update script failed.";
        return false;
    }

    QProcess process;
    AppUpdater_HideWindow( process );
    process.setProgram( "powershell.exe" );
    process.setArguments({ "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", QDir::toNativeSeparators( script ),
                           "-PackageDir", QDir::toNativeSeparators( m_packageDir ),
                           "-WorkDir",    QDir::toNativeSeparators( workDir()),
                           "-WaitPid",    QString::number( QCoreApplication::applicationPid()) });
    process.setWorkingDirectory( QDir::tempPath());

    if ( !process.startDetached())
    {
        *error = "Starting the installer failed: " + process.errorString();
        return false;
    }
#else
    const QString appImage = AppUpdater_AppImagePath();

    // rename() replaces the file at once; the running version keeps its old one
    if ( 0 != std::rename( QFile::encodeName( m_file.fileName()).constData(), QFile::encodeName( appImage ).constData()))
    {
        *error = "Replacing " + appImage + " failed: " + qt_error_string();
        m_file.remove();
        return false;
    }

    // The new version must not see the variables of this one
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    for ( const char * name : { "APPIMAGE", "APPDIR", "ARGV0", "OWD" }) environment.remove( name );

    QProcess process;
    process.setProgram( appImage );
    process.setProcessEnvironment( environment );
    process.setWorkingDirectory( QDir::homePath());

    if ( !process.startDetached())
    {
        *error = "The update is installed, but it did not start: " + process.errorString();
        return false;
    }
#endif

    return true;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
