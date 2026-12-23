// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      AboutMenu.cpp
*@brief     About information menu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup ABOUTMENU
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "AboutMenu.h"
#include "ui_AboutMenu.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QTime>
#include <QUrl>
#include <QMessageBox>
#include <QPixmap>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>

#include "GuiCommon.h"
#include "core/DeviceInterface.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Change log, CHANGE_LOG.md from the repository root (resources.qrc)
#define ABOUTMENU_CHANGELOG_PATH    ( ":/CHANGE_LOG.md" )

// Release notes lines shown in the update question
#define ABOUTMENU_NOTES_MAX_LINES   ( 14 )

// Version the user chose to skip (not asked about again at startup)
#define ABOUTMENU_SKIP_VERSION_KEY  ( "update/skipVersion" )

// Device API PDF, written to this folder in %TEMP% and opened
#define ABOUTMENU_API_DIR           ( "Shell_Utility" )

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    AboutMenu Constructor
*
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
AboutMenu::AboutMenu(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::AboutMenu)
{
    ui->setupUi(this);

    ui->logo->setPixmap( QPixmap( ":/icons/app_icon.png" ));
    ui->versionValue->setText( QString( "V%1" ).arg( APP_VERSION ));
    ui->qtValue->setText( qVersion());

    // Info card keeps its natural height, the change log takes the rest
    ui->infoCardLayout->setAlignment( ui->infoGrid, Qt::AlignTop );

    loadChangelog();

    // ---- Updates, right side of the info card ----
    QLabel *updateTitle = new QLabel( "Updates", ui->infoCard );
    updateTitle->setProperty( "fieldName", true );

    m_updateStatus = new QLabel( ui->infoCard );
    m_updateStatus->setTextFormat( Qt::RichText );
    m_updateStatus->setWordWrap( true );
    m_updateStatus->setMinimumWidth( 320 );

    m_checkBtn  = new QPushButton( "Check for updates", ui->infoCard );
    m_updateBtn = new QPushButton( ui->infoCard );
    m_checkBtn->setProperty( "secondary", true );
    m_updateBtn->setProperty( "primary", true );
    m_updateBtn->hide();

    connect( m_checkBtn,  &QPushButton::clicked, this, [this]() { checkForUpdates( false ); });
    connect( m_updateBtn, &QPushButton::clicked, this, &AboutMenu::startUpdate );

    QHBoxLayout *updateButtons = new QHBoxLayout();
    updateButtons->setSpacing( 8 );
    updateButtons->addWidget( m_checkBtn );
    updateButtons->addWidget( m_updateBtn );
    updateButtons->addStretch( 1 );

    QVBoxLayout *updateColumn = new QVBoxLayout();
    updateColumn->setSpacing( 8 );
    updateColumn->addWidget( updateTitle );
    updateColumn->addWidget( m_updateStatus );
    updateColumn->addLayout( updateButtons );
    updateColumn->addStretch( 1 );
    ui->infoCardLayout->addLayout( updateColumn );

    setUpdateStatus( "Not checked yet.", GUICOMMON_TEXT_DIM );

    // ---- Device API, right of the updates ----
    QLabel *apiTitle = new QLabel( "Device API", ui->infoCard );
    apiTitle->setProperty( "fieldName", true );

    QLabel *apiDesc = new QLabel( ui->infoCard );
    apiDesc->setTextFormat( Qt::RichText );
    apiDesc->setWordWrap( true );
    apiDesc->setMinimumWidth( 260 );
    apiDesc->setText( QString( "<span style=\"color:%1;\">The CLI commands a device must answer so "
                               "each page of the tool works, as a PDF for firmware developers.</span>" )
                      .arg( GUICOMMON_TEXT_DIM ));

    QPushButton *apiBtn = new QPushButton( "Device API description", ui->infoCard );
    apiBtn->setProperty( "secondary", true );
    apiBtn->setToolTip( "Generate the description as a PDF and open it" );
    connect( apiBtn, &QPushButton::clicked, this, &AboutMenu::openDeviceApi );

    QHBoxLayout *apiButtons = new QHBoxLayout();
    apiButtons->addWidget( apiBtn );
    apiButtons->addStretch( 1 );

    QVBoxLayout *apiColumn = new QVBoxLayout();
    apiColumn->setSpacing( 8 );
    apiColumn->addWidget( apiTitle );
    apiColumn->addWidget( apiDesc );
    apiColumn->addLayout( apiButtons );
    apiColumn->addStretch( 1 );
    ui->infoCardLayout->addLayout( apiColumn );

    // ---- Update sequence: check, download, unpack, install ----
    m_updater = new AppUpdater( this );

    connect( m_updater, &AppUpdater::checkFinished, this, &AboutMenu::checkFinished );

    connect( m_updater, &AppUpdater::downloadProgress, this, [this]( qint64 received, qint64 total )
    {
        if ( m_progress && ( total > 0 )) m_progress->setValue( static_cast<int>( received * 100 / total ));
    });

    connect( m_updater, &AppUpdater::downloadFinished, this, [this]( const QString &error )
    {
        if ( !error.isEmpty()) return updateFailed( error );

        m_progress->setCancelButton( nullptr );
        m_progress->setRange( 0, 0 );
        m_progress->setLabelText( "Preparing the update..." );
        m_updater->unpack();
    });

    connect( m_updater, &AppUpdater::unpackFinished, this, [this]( const QString &error )
    {
        if ( !error.isEmpty()) return updateFailed( error );

        QString startError;
        if ( !m_updater->startInstall( &startError )) return updateFailed( startError );

        // Installer waits for this process to exit, then starts the new version
        m_progress->setLabelText( "Installing, Shell utility restarts..." );
        QApplication::quit();
    });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    AboutMenu Destructor
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
AboutMenu::~AboutMenu()
{
    delete ui;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the change log built into the application
*
*           The file header (format description) is skipped, the view starts
*           with the newest version.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::loadChangelog(void)
{
    QFile file( ABOUTMENU_CHANGELOG_PATH );

    if ( !file.open( QIODevice::ReadOnly | QIODevice::Text ))
    {
        ui->changelogView->setPlainText( "Change log not available." );
        return;
    }

    QString text = QString::fromUtf8( file.readAll());

    const int first = text.indexOf( "\n## " );
    if ( first >= 0 ) text.remove( 0, first + 1 );

    ui->changelogView->setMarkdown( text );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Generate the Device API description as a PDF and open it
*
*           Written to %TEMP%/Shell_Utility. A PDF viewer may keep the last
*           file open, then the PDF gets the time in its name.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::openDeviceApi(void)
{
    QDir dir( QDir::temp().filePath( ABOUTMENU_API_DIR ));
    dir.mkpath( "." );

    const QString name = QString( "Shell_Utility_Device_API_V%1" ).arg( APP_VERSION );

    QString path  = dir.filePath( name + ".pdf" );
    QString error = DeviceInterface::writePdf( path, APP_VERSION );

    if ( !error.isEmpty())
    {
        path  = dir.filePath( name + QTime::currentTime().toString( "_HHmmss" ) + ".pdf" );
        error = DeviceInterface::writePdf( path, APP_VERSION );
    }

    if ( !error.isEmpty())
    {
        QMessageBox::warning( this, "Device API description", error );
        return;
    }

    if ( !QDesktopServices::openUrl( QUrl::fromLocalFile( path )))
    {
        QMessageBox::information( this, "Device API description",
                                  "No PDF viewer opened the file. It is here:\n" + QDir::toNativeSeparators( path ));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Check online for a newer version
*
* @param[in]    startup - Automatic check after startup: errors only in the
*                         status line, a skipped version is not asked about
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::checkForUpdates(const bool startup)
{
    m_startupCheck = startup;
    m_checkBtn->setEnabled( false );
    setUpdateStatus( "Checking...", GUICOMMON_TEXT_DIM );

    m_updater->check();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Update check finished
*
* @param[in]    error   - Empty on success
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::checkFinished(const QString &error)
{
    m_checkBtn->setEnabled( true );

    if ( !error.isEmpty())
    {
        setUpdateStatus( "Update check failed: " + error, GUICOMMON_TEXT_ERROR );
        if ( !m_startupCheck ) QMessageBox::warning( window(), "Check for updates", "Update check failed:\n" + error );
        return;
    }

    if ( !m_updater->isAvailable())
    {
        m_updateBtn->hide();
        setUpdateStatus( QString( "Shell utility is up to date (V%1)." ).arg( APP_VERSION ), GUICOMMON_TEXT_SUCCESS );
        emit updateAvailable( false );
        return;
    }

    const AppUpdater::Release &release = m_updater->release();

    setUpdateStatus( QString( "V%1 is available%2." )
                         .arg( release.version, release.date.isEmpty() ? QString() : " (" + release.date + ")" ),
                     GUICOMMON_TEXT_SUCCESS );

    m_updateBtn->setText( "Update to V" + release.version );
    m_updateBtn->show();

    emit updateAvailable( true );

    // At startup a skipped version is only shown here, not asked about
    if ( m_startupCheck && ( QSettings( "ShellUtility", "ShellUtility" ).value( ABOUTMENU_SKIP_VERSION_KEY ).toString() == release.version ))
    {
        return;
    }

    askToUpdate( m_startupCheck );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Ask whether to update now, with the release notes
*
* @param[in]    startup - Offer "Skip this version"
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::askToUpdate(const bool startup)
{
    const AppUpdater::Release &release = m_updater->release();

    // Release notes as simple HTML in the dialog font (headings bold, items
    // as list), first lines only. QTextDocument would embed its own fonts.
    QStringList lines = release.notes.split( '\n' );
    const bool  cut   = ( lines.size() > ABOUTMENU_NOTES_MAX_LINES );
    if ( cut ) lines = lines.mid( 0, ABOUTMENU_NOTES_MAX_LINES );

    QString notes;
    bool    list = false;
    for ( const QString &raw : std::as_const( lines ))
    {
        const QString line = raw.trimmed();
        const bool    item = line.startsWith( "- " ) || line.startsWith( "* " );

        if ( list && !item ) { notes += "</ul>"; list = false; }

        if ( line.startsWith( '#' ))
        {
            notes += "<p style='margin: 8px 0 2px 0'><b>" + QString( line ).remove( '#' ).trimmed().toHtmlEscaped() + "</b></p>";
        }
        else if ( item )
        {
            if ( !list ) { notes += "<ul style='margin: 0; -qt-list-indent: 1'>"; list = true; }
            notes += "<li>" + line.mid( 2 ).toHtmlEscaped() + "</li>";
        }
        else if ( !line.isEmpty())
        {
            notes += "<p>" + line.toHtmlEscaped() + "</p>";
        }
    }
    if ( list ) notes += "</ul>";
    if ( cut  ) notes += "<p style='color: #95a6a6'>Full change log on the About page after the update.</p>";

    QMessageBox box( window());
    box.setWindowTitle( "Update available" );
    box.setIcon( QMessageBox::Information );
    box.setText( QString( "Shell utility V%1 is available, you have V%2." ).arg( release.version, APP_VERSION ));
    if ( !notes.isEmpty()) box.setInformativeText( notes );

    QPushButton *updateNow = box.addButton( "Update now", QMessageBox::AcceptRole );
    box.addButton( "Later", QMessageBox::RejectRole );
    QPushButton *skip = startup ? box.addButton( "Skip this version", QMessageBox::DestructiveRole ) : nullptr;
    box.setDefaultButton( updateNow );

    // A message box sizes itself from its buttons' minimum widths, which the
    // stylesheet sets to one value for all ("Skip this version" was cut off)
    for ( QAbstractButton *btn : box.buttons())
    {
        btn->ensurePolished();
        btn->setMinimumWidth( btn->sizeHint().width());
    }

    box.exec();

    if ( box.clickedButton() == updateNow )
    {
        startUpdate();
    }
    else if (( nullptr != skip ) && ( box.clickedButton() == skip ))
    {
        QSettings( "ShellUtility", "ShellUtility" ).setValue( ABOUTMENU_SKIP_VERSION_KEY, release.version );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Download and install the available version
*
*           A copy that cannot replace itself (a build, an unzipped release)
*           offers the release file in the browser instead. The Ubuntu
*           package is updated by apt.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::startUpdate(void)
{
    const AppUpdater::Release &release = m_updater->release();

    if ( AppUpdater::isAptPackage())
    {
        QMessageBox box( QMessageBox::Information, "Update",
                         "Shell utility was installed with apt. Update it in a terminal:\n\n"
                         "sudo apt update && sudo apt install shell-utility", QMessageBox::Ok, window());
        box.setTextInteractionFlags( Qt::TextSelectableByMouse );
        box.exec();
        return;
    }

    if ( !AppUpdater::isInstalled())
    {
        if ( QMessageBox::Yes == QMessageBox::question( window(), "Update",
                 QString( "This copy of Shell utility cannot replace itself, because it is not the installed one or its folder is read-only.\n\n"
                          "Download the V%1 release instead?" ).arg( release.version )))
        {
            QDesktopServices::openUrl( release.url );
        }
        return;
    }

    if ( m_portOpen && ( QMessageBox::Yes != QMessageBox::question( window(), "Update",
             "Shell utility closes the device connection and restarts.\n\nUpdate now?" )))
    {
        return;
    }

    m_progress = new QProgressDialog( QString( "Downloading Shell utility V%1..." ).arg( release.version ), "Cancel", 0, 100, window());
    m_progress->setWindowTitle( "Update" );
    m_progress->setWindowModality( Qt::WindowModal );
    m_progress->setMinimumDuration( 0 );
    m_progress->setAutoClose( false );
    m_progress->setAutoReset( false );
    m_progress->setMinimumWidth( 400 );
    connect( m_progress, &QProgressDialog::canceled, m_updater, &AppUpdater::cancel );
    m_progress->show();

    m_updater->download();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Update could not be done: close the progress and tell why
*
* @param[in]    error   - Reason
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::updateFailed(const QString &error)
{
    if ( m_progress )
    {
        m_progress->close();
        m_progress->deleteLater();
        m_progress = nullptr;
    }

    if ( "Cancelled." != error ) QMessageBox::warning( window(), "Update", "Update failed:\n" + error );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Status line of the updates section
*
* @param[in]    text    - Status text
* @param[in]    color   - Text colour
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void AboutMenu::setUpdateStatus(const QString &text, const char *color)
{
    m_updateStatus->setText( QString( "<span style='color:%1'>%2</span>" ).arg( color, text.toHtmlEscaped()));
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
