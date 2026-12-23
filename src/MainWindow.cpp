// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      MainWindow.cpp
*@brief     Main application window
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup MAINWINDOW
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "MainWindow.h"
#include "ui_MainWindow.h"

#include <QDebug>
#include <QLabel>
#include <QPainter>
#include <QCloseEvent>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "GuiCommon.h"
#include "core/AppSettings.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Status bar colours: port closed, open, lost (device removed without disconnect)
#define MAINWINDOW_STATUS_CLOSED    ( "#546670" )  // Gray
#define MAINWINDOW_STATUS_OPEN      ( "#1f9d4d" )  // Green
#define MAINWINDOW_STATUS_LOST      ( "#e02424" )  // Red

// Brand band above the pages: height and logo height in px
#define MAINWINDOW_BAND_H           ( 48 )
#define MAINWINDOW_BAND_LOGO_H      ( 30 )

// Status bar counters refresh period
#define MAINWINDOW_STATUS_UPDATE_MS ( 100 )

// Online update check after startup (window shown first)
#define MAINWINDOW_UPDATE_CHECK_DELAY_MS    ( 3000 )

////////////////////////////////////////////////////////////////////////////////
// Static helpers
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint a navigation button in the active (selected) style
*
* @param[in]    btn     - Navigation push button to style
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow_NavButtonPaintActive(QPushButton *btn)
{
    btn->setStyleSheet( "background-color: #1e1e1e; color: #ffffff; font-weight: bold; border-left: 3px solid #f0625f;" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint a navigation button in the inactive (deselected) style
*
* @param[in]    btn     - Navigation push button to style
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow_NavButtonPaintNonActive(QPushButton *btn)
{
    btn->setStyleSheet( "background-color: #303031; color: #95a6a6; font-weight: normal; border-left: 3px solid transparent;" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Icon of the About navigation button: "i" in a circle
*
*           Drawn at twice the shown size, so it stays sharp on high DPI.
*
* @param[in]    badge   - Dot at the top right: update available
* @return       Icon
*/
////////////////////////////////////////////////////////////////////////////////
static QIcon MainWindow_InfoIcon(const bool badge)
{
    QPixmap pix( 52, 52 );
    pix.fill( Qt::transparent );

    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing );

    const QColor color( 0xb0, 0xb0, 0xb0 );

    // Circle
    p.setPen( QPen( color, 3.5 ));
    p.setBrush( Qt::NoBrush );
    p.drawEllipse( QPointF( 26, 26 ), 21, 21 );

    // "i": dot and stem
    p.setPen( Qt::NoPen );
    p.setBrush( color );
    p.drawEllipse( QPointF( 26, 15.5 ), 3, 3 );
    p.drawRoundedRect( QRectF( 23.5, 22, 5, 17 ), 2, 2 );

    if ( badge )
    {
        p.setPen( QPen( QColor( 0x30, 0x30, 0x31 ), 3 ));
        p.setBrush( QColor( 0x2e, 0xa0, 0x43 ));
        p.drawEllipse( QPointF( 42, 10 ), 8, 8 );
    }

    return QIcon( pix );
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup MAINWINDOW_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    MainWindow Constructor
*
*           Assembles the stacked-widget layout, wires all navigation buttons,
*           connects inter-widget signals, and sets up the status bar.
*
* @param[in]    parent  - Parent widget (nullptr for a top-level window)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    setWindowTitle( QString( "Shell utility V%1" ).arg( APP_VERSION ));

    setupBrandBand();

    // Better approach to have a separated UI forms for each page
    // Look at the tutorial: https://www.youtube.com/watch?v=27PvtxWlV-o&ab_channel=CrossControl
    ui->mainStackedWidget->addWidget( &ComMenu );
    ui->mainStackedWidget->addWidget( &CliMenu );
    ui->mainStackedWidget->addWidget( &ParMenu );
    ui->mainStackedWidget->addWidget( &AboutMenu );
    ui->mainStackedWidget->addWidget( &SettingsMenu );
    ui->mainStackedWidget->addWidget( &PlotMenu );
    ui->mainStackedWidget->addWidget( &ControlMenu );

    // Set communication settings as starting top stacked widget
    ui->mainStackedWidget->setCurrentWidget( &ComMenu );

    // Navigation buttons, their main widgets and the page names shown in the band
    struct Navigation
    {
        QPushButton *button;
        QWidget     *page;
        QString      title;
    };
    const QList<Navigation> navigation =
    {
        { ui->comNavigationBtn,     &ComMenu,     "Communication"           },
        { ui->cliNavigationBtn,     &CliMenu,     "Command Line Interface"  },
        { ui->parNavigationBtn,     &ParMenu,     "Parameters"              },
        { ui->plotNavigationBtn,    &PlotMenu,    "Plot"                    },
        { ui->ctrlNavigationBtn,    &ControlMenu, "Control"                 },
        { ui->settingsNavigationBtn, &SettingsMenu, "Settings"              },
        { ui->aboutNavigationBtn,   &AboutMenu,   "About"                   },
    };

    // On navigation button press show its main widget and paint it as active
    for ( const auto &nav : navigation )
    {
        QPushButton  *btn   = nav.button;
        QWidget      *page  = nav.page;
        const QString title = nav.title;

        connect( btn, &QPushButton::clicked, [this, btn, page, title]()
        {
            ui->mainStackedWidget->setCurrentWidget( stackPageFor( page ));
            brandTitle->setText( title );

            // Page in its own window: bring that window to the front
            if ( popOutPages.value( page ).window ) showPopOut( page );

            // setStyleSheet() re-polishes a widget against the whole app
            // stylesheet, so only the two buttons that change are restyled
            if ( btn == activeNavBtn ) return;

            if ( nullptr != activeNavBtn )
                MainWindow_NavButtonPaintNonActive( activeNavBtn );

            MainWindow_NavButtonPaintActive( btn );
            activeNavBtn = btn;
        });

        // Room for the label next to the active accent border
        btn->setMinimumWidth( 64 );
        MainWindow_NavButtonPaintNonActive( btn );
    }

    // Default state of navigation button
    MainWindow_NavButtonPaintActive( ui->comNavigationBtn );
    activeNavBtn = ui->comNavigationBtn;
    // Always starts on COM, the last page is not restored
    brandTitle->setText( navigation.first().title );

    // Pages that can be taken out into their own window
    setupPopOut( &CliMenu, CliMenu.popOutButton(), "CLI" );
    setupPopOut( &ParMenu, ParMenu.popOutButton(), "PAR" );
    setupPopOut( &PlotMenu, PlotMenu.popOutButton(), "PLOT" );
    setupPopOut( &ControlMenu, ControlMenu.popOutButton(), "CTRL" );

    // Enable/Disable widgets based on COM port state
    connect( &ComMenu, &ComMenu::ComPortOpen,   &CliMenu,  &CliMenu::enableAllWidgets  );
    connect( &ComMenu, &ComMenu::ComPortClosed, &CliMenu,  &CliMenu::disableAllWidgets );
    connect( &ComMenu, &ComMenu::ComPortOpen,   &ParMenu,  &ParMenu::enableAllWidgets  );
    connect( &ComMenu, &ComMenu::ComPortClosed, &ParMenu,  &ParMenu::disableAllWidgets );
    connect( &ComMenu, &ComMenu::ComPortOpen,   &PlotMenu, &PlotMenu::enableAllWidgets  );
    connect( &ComMenu, &ComMenu::ComPortClosed, &PlotMenu, &PlotMenu::disableAllWidgets );
    connect( &ComMenu, &ComMenu::ComPortOpen,   &ControlMenu, &ControlMenu::enableAllWidgets  );
    connect( &ComMenu, &ComMenu::ComPortClosed, &ControlMenu, &ControlMenu::disableAllWidgets );

    // Connect COM port transmit/receive
    connect( &CliMenu,  &CliMenu::transmitCommand,  &ComMenu, &ComMenu::ComPortTransmit );
    connect( &ParMenu,  &ParMenu::transmitCommand,  &ComMenu, &ComMenu::ComPortTransmit );
    connect( &ParMenu,  &ParMenu::printCommand,     &CliMenu, &CliMenu::printBackgroundCommand );

    connect( &PlotMenu, &PlotMenu::transmitCommand, &ComMenu, &ComMenu::ComPortTransmit );
    connect( &PlotMenu, &PlotMenu::printCommand,    &CliMenu, &CliMenu::printBackgroundCommand );

    // Lines received while a page waits for its response belong to that page:
    // the CLI shows them only with Verbose output. ComMenu emits each line
    // here before passing it to the pages, so a page still waits for the
    // line that ends its response.
    connect( &ComMenu, &ComMenu::ComPortNewLineReceived, &CliMenu, [this](const QString &line)
    {
        const bool background = ParMenu.waitsForResponse() || PlotMenu.waitsForResponse();

        if ( background ) CliMenu.backgroundLineReceived( line );
        else              CliMenu.newLineReceived( line );
    });
    connect( &ComMenu, &ComMenu::ComPortNewLineReceivedNormal, &ParMenu,  &ParMenu::newLineReceived       );
    connect( &ComMenu, &ComMenu::ComPortNewLineReceivedNormal, &PlotMenu, &PlotMenu::newLineReceived      );
    connect( &ComMenu, &ComMenu::ComPortNewLineReceivedStream, &PlotMenu, &PlotMenu::newLineReceivedStream);

    // Activity on COM port
    connect( &CliMenu, &CliMenu::transmitCommand,        this, &MainWindow::ComActivity );
    connect( &ComMenu, &ComMenu::ComPortNewLineReceived, this, &MainWindow::ComActivity );

    // Automatic focus on command line
    connect( ui->cliNavigationBtn, &QPushButton::clicked, &CliMenu, &CliMenu::focusOnCommandLine );

    connect( &ComMenu, &ComMenu::ComPortOpen,   this, &MainWindow::ComPortOpen   );
    connect( &ComMenu, &ComMenu::ComPortClosed, this, &MainWindow::ComPortClosed );
    connect( &ComMenu, &ComMenu::ComPortLost,   this, &MainWindow::ComPortLost   );

    // Add parameter to watch
    connect( &ParMenu,  &ParMenu::addToWatch,          &PlotMenu, &PlotMenu::addToWatch           );

    // CTRL: controls added in PAR, their reads/writes go through PAR
    connect( &ParMenu,     &ParMenu::addToControl,            &ControlMenu, &ControlMenu::addControl            );
    connect( &ParMenu,     &ParMenu::removeFromControl,       &ControlMenu, &ControlMenu::removeControl         );
    connect( &ParMenu,     &ParMenu::parametersLoaded,        &ControlMenu, &ControlMenu::parametersLoaded      );
    connect( &ParMenu,     &ParMenu::parameterValueChanged,   &ControlMenu, &ControlMenu::parameterValueChanged );
    connect( &ParMenu,     &ParMenu::controlRequestFailed,    &ControlMenu, &ControlMenu::controlRequestFailed  );
    connect( &ControlMenu, &ControlMenu::controlRequest,      &ParMenu,     &ParMenu::controlRequest            );
    connect( &ControlMenu, &ControlMenu::controlsChanged,     &ParMenu,     &ParMenu::setControlIds             );
    connect( &PlotMenu, &PlotMenu::parameterAddedToWatch, this,   &MainWindow::parameterAddedToWatch );
    connect( &PlotMenu, &PlotMenu::watchAddResult,        &ParMenu, &ParMenu::watchAddResult       );

    // For watch info reception
    connect( &PlotMenu, &PlotMenu::watchInfoRead, &ParMenu, &ParMenu::watchInfoRead );

    // Create labels for the status bar
    statusBarLeftLabel    = new QLabel( this );
    statusBarCentralLabel = new QLabel( this );
    statusBarRigthLabel   = new QLabel( this );

    // Create a container widget and set its layout
    QWidget    *container = new QWidget( this );
    QHBoxLayout *layout   = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(statusBarLeftLabel);
    layout->addStretch(); // Push central label to the middle
    layout->addWidget(statusBarCentralLabel);
    layout->addStretch(); // Push right label to the right
    layout->addWidget(statusBarRigthLabel);

    // Add the container widget to the status bar
    ui->statusbar->addPermanentWidget(container, 1);

    statusBarLeftLabel->setStyleSheet(    "QLabel { background-color: #546670; color: white; font-size: 14px; font-weight: normal; }" );
    statusBarCentralLabel->setStyleSheet( "QLabel { background-color: #546670; color: white; font-size: 14px; font-weight: normal; }" );
    statusBarRigthLabel->setStyleSheet(   "QLabel { background-color: #546670; color: white; font-size: 14px; font-weight: normal; }" );

    statusBarRigthLabel->clear();

    // Status bar counters, refreshed at most every MAINWINDOW_STATUS_UPDATE_MS
    statusUpdateTimer = new QTimer( this );
    statusUpdateTimer->setSingleShot( true );
    statusUpdateTimer->setInterval( MAINWINDOW_STATUS_UPDATE_MS );
    connect( statusUpdateTimer, &QTimer::timeout, this, &MainWindow::updateStatusCounters );
    updateStatusCounters();

    // Setup timer for clearing the central status label
    centralLableClearTimer = new QTimer(this);
    connect(centralLableClearTimer, &QTimer::timeout, this, &MainWindow::centralLableClearTimerCb);

    // Settings and About sit at the bottom of the navigation, as icons
    ui->settingsNavigationBtn->setIcon( settingsIcon( QColor( 0xb0, 0xb0, 0xb0 )));
    ui->settingsNavigationBtn->setIconSize( QSize( 26, 26 ));
    ui->aboutNavigationBtn->setIcon( MainWindow_InfoIcon( false ));
    ui->aboutNavigationBtn->setIconSize( QSize( 26, 26 ));

    // Parameter view: tree or table, set on the Settings page
    ParMenu.setTreeView( SettingsMenu.parameterTreeView());
    connect( &SettingsMenu, &SettingsMenu::parameterViewChanged, &ParMenu, &ParMenu::setTreeView );

    // Online update: badge when available, checked shortly after startup
    connect( &AboutMenu, &AboutMenu::updateAvailable, this, [this]( bool available )
    {
        ui->aboutNavigationBtn->setIcon( MainWindow_InfoIcon( available ));
        ui->aboutNavigationBtn->setToolTip( available ? "About - update available" : "About" );
    });
    connect( &ComMenu, &ComMenu::ComPortOpen,   &AboutMenu, [this]() { AboutMenu.setPortOpen( true );  });
    connect( &ComMenu, &ComMenu::ComPortClosed, &AboutMenu, [this]() { AboutMenu.setPortOpen( false ); });
    QTimer::singleShot( MAINWINDOW_UPDATE_CHECK_DELAY_MS, &AboutMenu, [this]() { AboutMenu.checkForUpdates( true ); });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    MainWindow Destructor
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
MainWindow::~MainWindow()
{
    // Pages in pop-out windows are members, move them back before destruction
    closePopOuts();

    delete ui;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Grey band above the pages: name of the shown page and the
*           logo
*
*           Only over the pages, the navigation keeps the full height. The
*           pages have no titles of their own, the band shows it.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::setupBrandBand(void)
{
    QWidget *band = new QWidget( this );
    band->setObjectName( "brandBand" );
    band->setAttribute( Qt::WA_StyledBackground );
    band->setFixedHeight( MAINWINDOW_BAND_H );

    brandTitle = new QLabel( band );
    brandTitle->setObjectName( "brandTitle" );

    // Larger than shown, so it stays sharp on high DPI
    QPixmap logo( ":/icons/app_icon.png" );
    logo = logo.scaledToHeight( MAINWINDOW_BAND_LOGO_H * 2, Qt::SmoothTransformation );
    logo.setDevicePixelRatio( 2.0 );

    QLabel *logoLabel = new QLabel( band );
    logoLabel->setObjectName( "brandLogo" );
    logoLabel->setPixmap( logo );

    QHBoxLayout *bandLayout = new QHBoxLayout( band );
    bandLayout->setContentsMargins( 24, 0, 24, 0 );
    bandLayout->addWidget( brandTitle );
    bandLayout->addStretch( 1 );
    bandLayout->addWidget( logoLabel );

    // Band and pages in one column, in place of the pages
    const int index = ui->horizontalLayout->indexOf( ui->mainStackedWidget );
    ui->horizontalLayout->removeWidget( ui->mainStackedWidget );

    QVBoxLayout *column = new QVBoxLayout();
    column->setContentsMargins( 0, 0, 0, 0 );
    column->setSpacing( 0 );
    column->addWidget( band );
    column->addWidget( ui->mainStackedWidget, 1 );
    ui->horizontalLayout->insertLayout( index, column, 1 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Main window closed: pop-out windows close with it
*
* @param[in]    event   - Close event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::closeEvent(QCloseEvent *event)
{
    // Pop-out windows save their geometry when they return (returnPage)
    closePopOuts();

    // Layout of this session, unless the settings were just reset
    if ( !AppSettings::isReset())
    {
        AppSettings::setValue( AppSettingsKey::WindowGeometry,  normalGeometry());
        AppSettings::setValue( AppSettingsKey::WindowMaximized, isMaximized());
        ParMenu.saveLayout();
    }

    QMainWindow::closeEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the window where and how it was at the last close
*
*           Maximized by default. A saved position outside every screen
*           (monitor removed) is not used.
*           NOTE: Maximizing before the window is shown leaves it at its
*           layout minimum size on Windows, while it still reports maximized
*           state. Show it normally first, maximize afterwards.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::showRestored(void)
{
    const QRect rect      = AppSettings::value( AppSettingsKey::WindowGeometry ).toRect();
    const bool  maximized = AppSettings::value( AppSettingsKey::WindowMaximized, true ).toBool();

    if ( rect.isValid() && ( nullptr != QGuiApplication::screenAt( rect.center())))
    {
        setGeometry( QRect( rect.topLeft(), rect.size().expandedTo( minimumSizeHint())));
    }
    else
    {
        resize( size().expandedTo( minimumSizeHint()));
    }

    show();

    if ( maximized )
    {
        QTimer::singleShot( 0, this, [this]() { setWindowState( Qt::WindowMaximized ); });
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Close every pop-out window, pages and plots return to the main window
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::closePopOuts(void)
{
    for ( auto it = popOutPages.begin(); it != popOutPages.end(); ++it )
    {
        if ( it->window ) it->window->close();
    }

    PlotMenu.closePopOuts();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Make a page able to go into its own window with its pop-out button
*
* @param[in]    page    - Page in the stacked widget
* @param[in]    button  - Pop-out button on the page
* @param[in]    title   - Page name shown in the window title
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::setupPopOut(QWidget *page, QPushButton *button, const QString &title)
{
    PopOutPage &entry = popOutPages[ page ];
    entry.button   = button;
    entry.title    = title;
    entry.geometry = AppSettings::value( AppSettingsKey::WindowPopOut + title ).toByteArray();

    connect( button, &QPushButton::clicked, this, [this, page]()
    {
        PopOutWindow *window = popOutPages.value( page ).window;

        if ( window ) window->close();
        else          popOutPage( page );
    });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Widget the stacked widget shows for a page
*
* @param[in]    page    - Page
* @return       The page, or its placeholder while the page is in its own window
*/
////////////////////////////////////////////////////////////////////////////////
QWidget *MainWindow::stackPageFor(QWidget *page) const
{
    const PopOutPage entry = popOutPages.value( page );
    return entry.window ? entry.placeholder : page;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Take a page out of the main window into its own window
*
*           The page widget is moved, so it keeps all its connections and
*           state. A placeholder takes its place in the stacked widget.
*
* @param[in]    page    - Page
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::popOutPage(QWidget *page)
{
    PopOutPage     &entry   = popOutPages[ page ];
    QStackedWidget *stack   = ui->mainStackedWidget;
    const bool      current = ( stack->currentWidget() == page );
    const QSize     size    = stack->size();

    // ---- Placeholder card ----
    entry.placeholder = new QWidget();

    QGroupBox *card = new QGroupBox( entry.placeholder );
    card->setProperty( "card", true );

    QLabel *title = new QLabel( QString( "%1 is open in a separate window" ).arg( entry.title ), card );
    title->setProperty( "cardTitle", true );
    QLabel *hint = new QLabel( "Close that window to bring the page back here.", card );

    QPushButton *showBtn = new QPushButton( "Show window", card );
    QPushButton *backBtn = new QPushButton( "Return to main window", card );
    showBtn->setProperty( "primary", true );
    backBtn->setProperty( "secondary", true );
    connect( showBtn, &QPushButton::clicked, this, [this, page]() { showPopOut( page ); });
    connect( backBtn, &QPushButton::clicked, this, [this, page]() { popOutPages.value( page ).window->close(); });


    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->setSpacing( 8 );
    buttons->addWidget( showBtn );
    buttons->addWidget( backBtn );
    buttons->addStretch( 1 );

    QVBoxLayout *cardLayout = new QVBoxLayout( card );
    cardLayout->setContentsMargins( 24, 20, 24, 20 );
    cardLayout->setSpacing( 12 );
    cardLayout->addWidget( title );
    cardLayout->addWidget( hint );
    cardLayout->addLayout( buttons );

    QVBoxLayout *pageLayout = new QVBoxLayout( entry.placeholder );
    pageLayout->setContentsMargins( 24, 16, 24, 16 );
    pageLayout->addWidget( card, 0, Qt::AlignTop );

    // Placeholder first, so the stack never shows another page meanwhile
    stack->insertWidget( stack->indexOf( page ), entry.placeholder );
    if ( current ) stack->setCurrentWidget( entry.placeholder );
    stack->removeWidget( page );

    // ---- Window ----
    entry.window = new PopOutWindow( page, entry.title, 0 );

    if ( entry.geometry.isEmpty() || !entry.window->restoreGeometry( entry.geometry ))
    {
        entry.window->resize( size );
        entry.window->move( pos() + QPoint( 40, 40 ));
    }

    connect( entry.window, &PopOutWindow::closed, this, [this, page]() { returnPage( page ); });

    entry.button->setIcon( popOutIcon( true ));
    entry.button->setToolTip( "Return to the main window" );

    entry.window->show();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Page window closed: page returns to its place in the main window
*
* @param[in]    page    - Page
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::returnPage(QWidget *page)
{
    PopOutPage     &entry = popOutPages[ page ];
    QStackedWidget *stack = ui->mainStackedWidget;

    if ( !entry.window ) return;

    entry.geometry = entry.window->saveGeometry();
    if ( !AppSettings::isReset()) AppSettings::setValue( AppSettingsKey::WindowPopOut + entry.title, entry.geometry );

    const bool current = ( stack->currentWidget() == entry.placeholder );

    stack->insertWidget( stack->indexOf( entry.placeholder ), page );
    if ( current ) stack->setCurrentWidget( page );
    stack->removeWidget( entry.placeholder );

    entry.placeholder->deleteLater();
    entry.window->deleteLater();
    entry.placeholder = nullptr;
    entry.window      = nullptr;

    entry.button->setIcon( popOutIcon( false ));
    entry.button->setToolTip( "Open in a separate window" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bring a page's window to the front (also when minimized)
*
* @param[in]    page    - Page
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::showPopOut(QWidget *page)
{
    PopOutWindow *window = popOutPages.value( page ).window;
    if ( !window ) return;

    if ( window->isMinimized()) window->showNormal();
    window->raise();
    window->activateWindow();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Central status label clear timer callback
*
*           Clears the transient central status bar label (e.g. "added to watch"
*           notice) after its display timeout has elapsed.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::centralLableClearTimerCb()
{
    statusBarCentralLabel->clear();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set background colour of the whole status bar
*
* @param[in]    color   - CSS colour, one of MAINWINDOW_STATUS_*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::setStatusBarColor(const char *color)
{
    const QString style = QStringLiteral( "background-color: %1; color: white; font-size: 12px; font-weight: normal;" ).arg( color );

    ui->statusbar->setStyleSheet(         "QStatusBar { " + style + " }" );
    statusBarRigthLabel->setStyleSheet(   "QLabel { "     + style + " }" );
    statusBarCentralLabel->setStyleSheet( "QLabel { "     + style + " }" );
    statusBarLeftLabel->setStyleSheet(    "QLabel { "     + style + " }" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    COM port lost slot — device removed without a disconnect click
*
*           Status bar stays red until the port is opened again.
*
* @param[in]    name    - Lost port name (e.g. "COM3")
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::ComPortLost(const QString name)
{
    setStatusBarColor( MAINWINDOW_STATUS_LOST );
    statusBarRigthLabel->setText( QStringLiteral( "connection lost <b> %1 </b>" ).arg( name ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    COM port opened slot — updates status bar colour and info text
*
* @param[in]    name        - Opened port name (e.g. "COM3")
* @param[in]    baudrate    - Active baud rate
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::ComPortOpen(const QString name, const int baudrate)
{
    statusBarRigthLabel->clear();

    const QString bullet    = QString::fromUtf8(" \xC2\xB7 "); // " · "
    const QString infoLabel = QStringLiteral("port <b> %1 %2 </b> baud <b> %3").arg(name, bullet, QString::number(baudrate));
    statusBarRigthLabel->setText( infoLabel );

    setStatusBarColor( MAINWINDOW_STATUS_OPEN );

    // Update status bar on COM activity
    ComActivity(nullptr);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    COM port closed slot — resets status bar colour and returns to home
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::ComPortClosed(void)
{
    statusBarRigthLabel->clear();

    setStatusBarColor( MAINWINDOW_STATUS_CLOSED );

    // Update status bar on COM activity
    ComActivity(nullptr);

    // Emulate COM button press to return to home screen. CLI, PAR, PLOT and CTRL
    // keep their content over a disconnect (device reset, tests without the
    // device), so they stay shown.
    const QWidget *current = ui->mainStackedWidget->currentWidget();
    if  (   ( &CliMenu     != current )
        &&  ( &ParMenu     != current )
        &&  ( &PlotMenu    != current )
        &&  ( &ControlMenu != current ))
    {
        ui->comNavigationBtn->click();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameter added to watch slot — shows a transient notice in the
*           central status bar label and starts the clear timer
*
* @param[in]    par     - Added parameter (nullptr when the watch list is full)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::parameterAddedToWatch(Parameter *par)
{
    statusBarCentralLabel->clear();

    if ( nullptr != par )
    {
        statusBarCentralLabel->setText( "<b>Parameter ID " + par->getId() +" added to watch...</b>" );
    }
    else
    {
        statusBarCentralLabel->setText( "<b>Maximum number of parameters in watch reached!</b>" );
    }

    centralLableClearTimer->start( 2000 );

    // Update status bar
    ComActivity(QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Update the left status bar label with current RX/TX byte counters
*           and parameter/watch-channel counts
*
* @param[in]    data    - Unused (signal carries the received line but the label
*                         only needs aggregate counters)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::ComActivity(const QString &data)
{
    // Unused
    (void) data;

    // Called for every received line: coalesce into one update per period
    if ( !statusUpdateTimer->isActive())
        statusUpdateTimer->start();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Refresh status bar counters (rx, tx, #par, #watch) and PLOT button
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void MainWindow::updateStatusCounters(void)
{

    const QString bullet = QString::fromUtf8(" \xC2\xB7 "); // " · "

    const QString leftLabelText = QStringLiteral("rx<b> %1 %2 </b> tx <b> %3 %4 </b> #par <b> %5 %6 </b> #watch <b> %7 </b>")
                                .arg(QString::number( ComMenu.getRxCnt()),
                                     bullet,
                                     QString::number( ComMenu.getTxCnt()),
                                     bullet,
                                     QString::number( ParMenu.getNumberOfParams()),
                                     bullet,
                                     QString::number( PlotMenu.getWatchChannelCount()));

    // Update status bar with transmitted/received bytes
    statusBarLeftLabel->clear();
    statusBarLeftLabel->setText( leftLabelText );

    // Show "CTRL" button only when at least one parameter has been loaded.
    // PLOT is always shown: imported stream files are viewed without a device.
    ui->ctrlNavigationBtn->setVisible( ParMenu.getNumberOfParams() > 0 );
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
