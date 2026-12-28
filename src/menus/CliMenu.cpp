// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      CliMenu.cpp
*@brief     Command Line Interface (CLI) Menu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup "CLI_MENU"
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "CliMenu.h"
#include "ui_CliMenu.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTextStream>

#include "comm/Cli.h"
#include "core/Common.h"
#include "GuiCommon.h"
#include "core/AppSettings.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QMenu>

#include "menus/RemovableRow.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Shell utility command text color
constexpr QColor GUICOMMON_CONSOLE_CMD_TEXT_COLOR( 0x62, 0xb6, 0xd9 );

// Prompt before a typed command
constexpr QColor GUICOMMON_CONSOLE_PROMPT_COLOR( 0x53, 0xc6, 0x53 );

// Device response text color
constexpr QColor GUICOMMON_CONSOLE_DEV_TEXT_COLOR( 0xcc, 0xcc, 0xcc );

// Custom command buttons show at most this width of their command
#define CLIMENU_CUSTOM_BTN_TEXT_W   ( 220 )

// The answer to "help" ends when no command came for this long, in ms
#define CLIMENU_HELP_TIMEOUT_MS     ( 2000 )

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup CLI_MENU_API
* @{ <!-- BEGIN GROUP -->
*
* 	Following function are part of CLI Menu API.
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    CliMenu Class Constructor
*
* @param[in]    parent  - Parent object
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
CliMenu::CliMenu(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CliMenu)
{
    ui->setupUi(this);

    // Pop-out button right of the options title: the console card has no
    // title, so the console gets that height
    m_popOutBtn = createPopOutButton( this );
    const int titleIdx = ui->cliOptionsLayout->indexOf( ui->cliOptionsTitle );
    ui->cliOptionsLayout->removeWidget( ui->cliOptionsTitle );

    QHBoxLayout *titleRow = new QHBoxLayout();
    titleRow->addWidget( ui->cliOptionsTitle );
    titleRow->addStretch( 1 );
    titleRow->addWidget( m_popOutBtn );
    ui->cliOptionsLayout->insertLayout( titleIdx, titleRow );

    // System commands at the bottom of the options card next to the console,
    // the space above them is taken by this spacer (see updateOptionsSpacer)
    m_systemSpacer = new QSpacerItem( 0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed );
    ui->cliOptionsLayout->insertItem( ui->cliOptionsLayout->indexOf( ui->cliSystemSeparator ), m_systemSpacer );
    ui->cliColumns->installEventFilter( this );

    // Disable all widgets, as COM port is closed
    disableAllWidgets();

    // User settings: switches (not Freeze, it is for the moment) and the
    // custom commands of the last session
    AppSettings::bindSwitch( ui->msgTimestampCBox,  AppSettingsKey::CliTimestamps );
    AppSettings::bindSwitch( ui->showRawMsgCBox,    AppSettingsKey::CliRawTraffic );
    AppSettings::bindSwitch( ui->verboseOutputCBox, AppSettingsKey::CliVerbose );

    for ( const QString &cmd : AppSettings::value( AppSettingsKey::CliCustomCommands ).toStringList())
    {
        addCustomButton( cmd );
    }

    // The history of the last session. Not saved again after a reset of the
    // settings, or the old commands would come back.
    CliConsole * console = ui->cliConsoleTextEdit;
    console->setHistory( AppSettings::value( AppSettingsKey::CliHistory ).toStringList());

    console->setCommands( Cli::commandNames());

    connect( console, &CliConsole::commandEntered, this, &CliMenu::sendCommand );
    connect( console, &CliConsole::inputDropped,   this, [this](const QString &text) { printPromptLine( text + "^C" ); });
    connect( console, &CliConsole::clearedByUser,  this, &CliMenu::consoleCleared );
    connect( console, &CliConsole::historyChanged, this, [console]()
    {
        if ( !AppSettings::isReset()) AppSettings::setValue( AppSettingsKey::CliHistory, console->history());
    });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    CliMenu Class Destructor
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
CliMenu::~CliMenu()
{
    delete ui;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print a line to the console
*
*           Respects the freeze, raw-message, and timestamp checkboxes.
*
* @param[in]    parts   - Text of the line, in pieces of one format
* @param[in]    force   - Also a stream line without raw traffic (sent commands)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::printToConsole(QList<CliConsole::Part> parts, const bool force)
{
    // Console is frozen: do not print anything
    if ( ui->freezeConsoleCBox->isChecked() || parts.isEmpty()) return;

    // Stream lines only with raw traffic
    if ( !force && !ui->showRawMsgCBox->isChecked() && CommonIsReceivedNewLineStream( parts.first().text )) return;

    if ( ui->msgTimestampCBox->isChecked())
    {
        const QString now = QDateTime::currentDateTime().toString( "dd.MM.yyyy hh:mm:ss.zzz" );
        parts.prepend({ "(" + now + ") ", parts.first().color, parts.first().bold });
    }

    ui->cliConsoleTextEdit->appendLine( parts );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print the prompt with a typed command, as it was on the prompt line
*
* @param[in]    text    - Typed text
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::printPromptLine(const QString &text)
{
    printToConsole({{ ui->cliConsoleTextEdit->prompt(), GUICOMMON_CONSOLE_PROMPT_COLOR, true },
                    { text, GUICOMMON_CONSOLE_CMD_TEXT_COLOR, true }}, true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show a command after the prompt and send it to the device
*
* @param[in]    cmd     - Command, empty (Enter alone) sends nothing
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::sendCommand(const QString &cmd)
{
    printPromptLine( cmd );

    if ( cmd.isEmpty()) return;

    m_helpPending = ( "help" == cmd.trimmed());
    if ( m_helpPending )
    {
        m_deviceCommands.clear();
        m_helpTimer.start();
    }
    emit transmitCommand( cmd );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the name in the prompt
*
* @param[in]    name    - Name, shown as "name> "
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::setPromptName(const QString &name)
{
    ui->cliConsoleTextEdit->setPrompt( name + "> " );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print a sent command in the command colour (bold, forced)
*
* @param[in]    text    - Command string
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::printCommand(const QString &text)
{
    printToConsole({{ text, GUICOMMON_CONSOLE_CMD_TEXT_COLOR, true }}, true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print a command another page sent, only with verbose output
*
* @param[in]    text    - Command string
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::printBackgroundCommand(const QString &text)
{
    if ( ui->verboseOutputCBox->isChecked())
    {
        printCommand( text );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print a normal device response line
*
* @param[in]    text    - Response line
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::printNormal(const QString &text)
{
    printToConsole({{ text, GUICOMMON_CONSOLE_DEV_TEXT_COLOR, false }});
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print an error response line in red
*
* @param[in]    text    - Error line
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::printError(const QString &text)
{
    printToConsole({{ text, Qt::red, false }});
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print a warning response line in yellow
*
* @param[in]    text    - Warning line
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::printWarning(const QString &text)
{
    printToConsole({{ text, Qt::yellow, false }});
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Move keyboard focus to the console
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::focusOnCommandLine()
{
    ui->cliConsoleTextEdit->setFocus();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Enable all interactive widgets — slot triggered on COM port open
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::enableAllWidgets()
{
    ui->cliConsoleTextEdit->setActive(true);

    ui->msgTimestampCBox->setEnabled(true);
    ui->showRawMsgCBox->setEnabled(true);
    ui->verboseOutputCBox->setEnabled(true);
    ui->freezeConsoleCBox->setEnabled(true);

    ui->helpBtn->setEnabled(true);
    ui->resetBtn->setEnabled(true);

    for ( RemovableRow *row : std::as_const( customRows ))
    {
        row->button()->setEnabled( true );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Disable all interactive widgets — slot triggered on COM port close
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::disableAllWidgets()
{
    ui->cliConsoleTextEdit->setActive(false);

    ui->msgTimestampCBox->setEnabled(false);
    ui->showRawMsgCBox->setEnabled(false);
    ui->verboseOutputCBox->setEnabled(false);
    ui->freezeConsoleCBox->setEnabled(false);

    ui->helpBtn->setEnabled(false);
    ui->resetBtn->setEnabled(false);

    for ( RemovableRow *row : std::as_const( customRows ))
    {
        row->button()->setEnabled( false );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Line of the answer to "help": its command is offered by Tab
*
*           A line is "name    description": at least two spaces, a tab or " - "
*           after the name.
*
* @param[in]    line    - Received line
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::learnCommand(const QString &line)
{
    if ( m_helpTimer.elapsed() > CLIMENU_HELP_TIMEOUT_MS )
    {
        m_helpPending = false;
        return;
    }

    static const QRegularExpression helpRe( "^\\s*([A-Za-z_]\\w*)(?:\\s{2,}|\\t| - )\\s*\\S" );

    const QRegularExpressionMatch match = helpRe.match( line );
    if ( !match.hasMatch()) return;

    m_helpTimer.start();
    m_deviceCommands.append( match.captured( 1 ));
    ui->cliConsoleTextEdit->setCommands( Cli::commandNames() + m_deviceCommands );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    New line received from device — classify and print with colour coding
*
*           Lines containing "ERR" are printed red, "WAR" yellow, everything
*           else in the normal device response colour.
*
* @param[in]    line    - Received text line (without terminator)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::newLineReceived(const QString &line)
{
    if ( m_helpPending ) learnCommand( line );

    if ( -1 != line.indexOf( "ERR" ))
    {
        printError( line );
    }
    else if ( -1 != line.indexOf( "WAR" ))
    {
        printWarning( line );
    }
    else
    {
        printNormal( line );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Line received while another page waits for its response, printed
*           only with verbose output
*
* @param[in]    line    - Received text line (without terminator)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::backgroundLineReceived(const QString &line)
{
    if ( ui->verboseOutputCBox->isChecked())
    {
        newLineReceived( line );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Clear console button clicked
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_clearBtn_clicked()
{
    ui->cliConsoleTextEdit->clearOutput();
    focusOnCommandLine();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Export console button clicked — save console content to a text file
*
* @note     Works without a connected device, like clearing the console.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_exportBtn_clicked()
{
    const QString name = GuiCommonExportFileName( "cli", "txt" );
    const QString path = QFileDialog::getSaveFileName( this, "Export console",
                                                       QDir( m_exportDir ).filePath( name ),
                                                       "Text files (*.txt);;All files (*)" );
    if ( path.isEmpty())
        return;

    m_exportDir = QFileInfo( path ).absolutePath();

    QFile file( path );

    if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ))
    {
        QMessageBox::warning( this, "Export console", "Cannot write file:\n" + file.errorString());
        return;
    }

    QTextStream out( &file );
    out << ui->cliConsoleTextEdit->outputText();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Help button clicked — sends the "help" command
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_helpBtn_clicked()
{
    sendQuickCommand( "help" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Reset button clicked — sends the "reset" command
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_resetBtn_clicked()
{
    sendQuickCommand( "reset" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Send the command of a button like one typed in the command line
*
*           It is echoed and added to the history, text typed at the prompt stays.
*
* @param[in]    cmd     - Command
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::sendQuickCommand(const QString &cmd)
{
    ui->cliConsoleTextEdit->addToHistory( cmd );
    sendCommand( cmd );
    focusOnCommandLine();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Add custom command button clicked — asks for the command
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_addCustomBtn_clicked()
{
    QString cmd;

    if ( !askCustomCommand( "Add custom command", cmd )) return;

    addCustomButton( cmd );
    saveCustomCommands();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Save the custom commands, in their order
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::saveCustomCommands(void)
{
    QStringList cmds;

    for ( const RemovableRow *row : std::as_const( customRows ))
    {
        cmds.append( row->button()->property( "command" ).toString());
    }

    AppSettings::setValue( AppSettingsKey::CliCustomCommands, cmds );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Ask for the text of a custom command
*
* @param[in]    title   - Dialog title
* @param[in,out] cmd    - Command shown at start, the entered command on Apply
* @return   true on Apply with a non-empty command
*/
////////////////////////////////////////////////////////////////////////////////
bool CliMenu::askCustomCommand(const QString &title, QString &cmd)
{
    QInputDialog dialog( this );
    dialog.setWindowTitle( title );
    dialog.setLabelText( "Command:" );
    dialog.setTextValue( cmd );
    dialog.setOkButtonText( "Apply" );
    dialog.setCancelButtonText( "Cancel" );
    dialog.resize( 420, dialog.sizeHint().height());

    if ( QDialog::Accepted != dialog.exec()) return false;

    const QString text = dialog.textValue().trimmed();
    if ( text.isEmpty()) return false;

    cmd = text;
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Append a custom command button above the add button
*
*           Click sends the command, right click edits or removes it.
*
* @param[in]    cmd     - Command
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::addCustomButton(const QString &cmd)
{
    // One row: command button, remove cross on its right that slides in on
    // hover. The cross works without a device, unlike the command button.
    QPushButton * btn = new QPushButton();
    btn->setProperty( "secondary", true );
    btn->setEnabled( ui->helpBtn->isEnabled());
    btn->setContextMenuPolicy( Qt::CustomContextMenu );
    setCustomButtonCmd( btn, cmd );

    RemovableRow * row = new RemovableRow( btn, "Remove this command", ui->cliOptionsBox );

    connect( btn, &QPushButton::clicked, this, [this, btn]()
    {
        sendQuickCommand( btn->property( "command" ).toString());
    });
    connect( btn, &QPushButton::customContextMenuRequested, this, [this, btn](const QPoint &pos)
    {
        showCustomMenu( btn, pos );
    });
    connect( row, &RemovableRow::removeClicked, this, [this, btn]()
    {
        removeCustomButton( btn );
    });

    ui->cliCustomLayout->addWidget( row );
    customRows.append( row );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Console and options columns resized: place System commands
*
* @param[in]    obj     - Watched object
* @param[in]    event   - Event
* @return   false, the event is passed on
*/
////////////////////////////////////////////////////////////////////////////////
bool CliMenu::eventFilter(QObject *obj, QEvent *event)
{
    const QEvent::Type type = event->type();

    if (( obj == ui->cliColumns ) && ( QEvent::Resize == type ))
    {
        updateOptionsSpacer();
    }

    return QWidget::eventFilter( obj, event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Keep System commands at the bottom of the options card
*
*           Side by side with the console the card is as tall as the console
*           and the spacer above System commands takes the free space.
*           Stacked below the console (narrow page) the spacer is not
*           stretched: it would make the card take height from the console.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::updateOptionsSpacer(void)
{
    const bool                sideBySide = ( ui->cliColumns->width() >= ui->cliColumns->breakpoint());
    const QSizePolicy::Policy policy     = sideBySide ? QSizePolicy::Expanding : QSizePolicy::Fixed;

    if ( m_systemSpacer->sizePolicy().verticalPolicy() == policy ) return;

    m_systemSpacer->changeSize( 0, 0, QSizePolicy::Minimum, policy );
    ui->cliOptionsLayout->invalidate();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Remove a custom command button with its row
*
* @param[in]    btn     - Custom command button
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::removeCustomButton(QPushButton *btn)
{
    for ( int i = 0; i < customRows.size(); i++ )
    {
        if ( btn != customRows[i]->button()) continue;

        RemovableRow *row = customRows.takeAt( i );
        row->hide();
        saveCustomCommands();

        // Later: the click that asked for it is still being handled
        row->deleteLater();
        return;
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the command of a custom command button
*
*           Long commands are elided on the button, the tooltip shows all.
*
* @param[in]    btn     - Custom command button
* @param[in]    cmd     - Command
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::setCustomButtonCmd(QPushButton *btn, const QString &cmd)
{
    btn->setProperty( "command", cmd );
    btn->setText( btn->fontMetrics().elidedText( cmd, Qt::ElideRight, CLIMENU_CUSTOM_BTN_TEXT_W ));
    btn->setToolTip( "Send \"" + cmd + "\"\nRight click to edit" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Right-click menu of a custom command button: edit, remove
*
* @param[in]    btn     - Custom command button
* @param[in]    pos     - Click position in the button
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::showCustomMenu(QPushButton *btn, const QPoint &pos)
{
    QMenu     menu( this );
    QAction * editAct   = menu.addAction( "Edit..." );
    QAction * removeAct = menu.addAction( "Remove" );
    QAction * chosen    = menu.exec( btn->mapToGlobal( pos ));

    if ( editAct == chosen )
    {
        QString cmd = btn->property( "command" ).toString();

        if ( askCustomCommand( "Edit custom command", cmd ))
        {
            setCustomButtonCmd( btn, cmd );
            saveCustomCommands();
        }
    }
    else if ( removeAct == chosen )
    {
        removeCustomButton( btn );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Timestamp checkbox state changed — return focus to command line
*
* @param[in]    arg1    - New checkbox state (unused)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_msgTimestampCBox_stateChanged(int arg1)
{
    (void) arg1;
    focusOnCommandLine();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Freeze console checkbox state changed — return focus to command line
*
* @param[in]    arg1    - New checkbox state (unused)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_freezeConsoleCBox_stateChanged(int arg1)
{
    (void) arg1;
    focusOnCommandLine();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show raw message checkbox state changed — return focus to command line
*
* @param[in]    arg1    - New checkbox state (unused)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_showRawMsgCBox_stateChanged(int arg1)
{
    (void) arg1;
    focusOnCommandLine();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Verbose output checkbox state changed — return focus to command line
*
* @param[in]    arg1    - New checkbox state (unused)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void CliMenu::on_verboseOutputCBox_stateChanged(int arg1)
{
    (void) arg1;
    focusOnCommandLine();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
