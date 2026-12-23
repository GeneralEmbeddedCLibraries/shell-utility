// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      SettingsMenu.cpp
*@brief     Settings page: how the tool shows things
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup SETTINGSMENU
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "SettingsMenu.h"

#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QMessageBox>
#include <QScrollArea>
#include <QSysInfo>

#include "core/AppSettings.h"
#include "core/Common.h"
#include "GuiCommon.h"
#include <QVBoxLayout>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Settings card width, so the descriptions keep a readable line length
#define SETTINGSMENU_CARD_MAX_W     ( 760 )

// Line termination field width
#define SETTINGSMENU_TERMINATION_W  ( 180 )

// Longest prompt name
#define SETTINGSMENU_PROMPT_MAX     ( 32 )

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup SETTINGSMENU_API
* @{ <!-- BEGIN GROUP -->
*
*   Following functions are part of the Settings page API.
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    SettingsMenu Constructor
*
* @param[in]    parent  - Parent widget
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
SettingsMenu::SettingsMenu(QWidget *parent)
    : QWidget( parent )
{
    // The cards scroll in a low window
    QVBoxLayout * outer = new QVBoxLayout( this );
    outer->setContentsMargins( 0, 0, 0, 0 );

    QScrollArea * scroll = new QScrollArea( this );
    scroll->setObjectName( "settingsScroll" );
    scroll->setWidgetResizable( true );
    outer->addWidget( scroll );

    QWidget * content = new QWidget( scroll );
    content->setObjectName( "settingsContent" );
    // As wide as the cards, or the height of their wrapped texts is computed
    // for the full page width and comes out too small
    content->setMaximumWidth( SETTINGSMENU_CARD_MAX_W + 2 * 24 );
    scroll->setWidget( content );

    QVBoxLayout * page = new QVBoxLayout( content );
    page->setContentsMargins( 24, 16, 24, 16 );
    page->setSpacing( 16 );
    page->setAlignment( Qt::AlignTop | Qt::AlignLeft );

    // Parameters card
    QGroupBox * card = new QGroupBox( this );
    card->setProperty( "card", true );
    card->setMaximumWidth( SETTINGSMENU_CARD_MAX_W );
    page->addWidget( card );

    QVBoxLayout * v = new QVBoxLayout( card );
    v->setSpacing( 12 );

    QLabel * title = new QLabel( "Parameters", card );
    title->setProperty( "cardTitle", true );
    v->addWidget( title );

    QLabel * viewTitle = new QLabel( "Parameter view", card );
    viewTitle->setProperty( "sectionTitle", true );
    v->addWidget( viewTitle );

    // Tree | Table segment toggle
    QWidget     * bar       = new QWidget( card );
    QHBoxLayout * barLayout = new QHBoxLayout( bar );
    barLayout->setContentsMargins( 0, 0, 0, 0 );
    barLayout->setSpacing( 0 );

    m_treeBtn  = new QPushButton( "Tree", bar );
    m_tableBtn = new QPushButton( "Table", bar );
    for ( QPushButton * btn : { m_treeBtn, m_tableBtn })
    {
        btn->setCheckable( true );
        btn->setAutoExclusive( true );
        barLayout->addWidget( btn );
    }
    m_treeBtn->setProperty( "segment", "first" );
    m_tableBtn->setProperty( "segment", "last" );
    barLayout->addStretch( 1 );
    v->addWidget( bar );

    QLabel * desc = new QLabel( card );
    desc->setWordWrap( true );
    desc->setTextFormat( Qt::RichText );
    desc->setText(
        "Choose how the Parameters page shows the parameters read from the device.<br><br>"
        "<b>Tree.</b> Parameters sit in groups that open and close, one row each "
        "with ID, name, value and unit. Click a parameter to see its default, range "
        "and description on the right, and change it with a switch, a slider or a "
        "typed value. Use it for devices with many parameters.<br><br>"
        "<b>Table.</b> All parameters in one table, one row each with ID, name, "
        "value, unit and description. Click a row to type a new value in the field "
        "below the table. Double-click a row to read its value from the device." );
    v->addWidget( desc );

    // Tree for a new install
    const bool tree = parameterTreeView();
    m_treeBtn->setChecked( tree );
    m_tableBtn->setChecked( !tree );

    connect( m_treeBtn, &QPushButton::toggled, this, [this](bool checked)
    {
        AppSettings::setValue( AppSettingsKey::ParameterView, checked ? "tree" : "table" );
        emit parameterViewChanged( checked );
    });

    // Communication card
    QGroupBox * comCard = new QGroupBox( this );
    comCard->setProperty( "card", true );
    comCard->setMaximumWidth( SETTINGSMENU_CARD_MAX_W );
    page->addWidget( comCard );

    QVBoxLayout * c = new QVBoxLayout( comCard );
    c->setSpacing( 12 );

    QLabel * comTitle = new QLabel( "Communication", comCard );
    comTitle->setProperty( "cardTitle", true );
    c->addWidget( comTitle );

    QLabel * terminationTitle = new QLabel( "Line termination", comCard );
    terminationTitle->setProperty( "sectionTitle", true );
    c->addWidget( terminationTitle );

    QWidget     * row       = new QWidget( comCard );
    QHBoxLayout * rowLayout = new QHBoxLayout( row );
    rowLayout->setContentsMargins( 0, 0, 0, 0 );
    rowLayout->setSpacing( 12 );

    m_terminationEdit = new QLineEdit( row );
    m_terminationEdit->setFixedWidth( SETTINGSMENU_TERMINATION_W );
    m_terminationEdit->setText( AppSettings::value( AppSettingsKey::LineTermination, COMMON_LINE_TERMINATION_DEFAULT ).toString());
    rowLayout->addWidget( m_terminationEdit );

    QPushButton * defaultBtn = new QPushButton( "Default", row );
    defaultBtn->setProperty( "secondary", true );
    defaultBtn->setToolTip( QString( "Use %1" ).arg( COMMON_LINE_TERMINATION_DEFAULT ));
    rowLayout->addWidget( defaultBtn );

    m_terminationInfo = new QLabel( row );
    m_terminationInfo->setTextFormat( Qt::PlainText );
    m_terminationInfo->setWordWrap( true );
    rowLayout->addWidget( m_terminationInfo, 1 );
    c->addWidget( row );

    QLabel * terminationDesc = new QLabel( comCard );
    terminationDesc->setWordWrap( true );
    terminationDesc->setTextFormat( Qt::PlainText );
    terminationDesc->setText(
        "Added to the end of every command, and expected at the end of every line "
        "from the device. Press Enter to use it. Write special characters as \\r, "
        "\\n, \\t, \\0, \\\\ or \\xHH (hex byte)." );
    c->addWidget( terminationDesc );

    // A saved text that cannot be used (edited by hand): the default
    m_termination = CommonParseTermination( m_terminationEdit->text());
    if ( m_termination.isEmpty())
    {
        m_terminationEdit->setText( COMMON_LINE_TERMINATION_DEFAULT );
        m_termination = CommonParseTermination( COMMON_LINE_TERMINATION_DEFAULT );
    }
    showTerminationInUse();

    connect( m_terminationEdit, &QLineEdit::editingFinished, this, &SettingsMenu::applyTermination );
    connect( defaultBtn, &QPushButton::clicked, this, [this]()
    {
        m_terminationEdit->setText( COMMON_LINE_TERMINATION_DEFAULT );
        applyTermination();
    });

    // Console card
    QGroupBox * cliCard = new QGroupBox( this );
    cliCard->setProperty( "card", true );
    cliCard->setMaximumWidth( SETTINGSMENU_CARD_MAX_W );
    page->addWidget( cliCard );

    QVBoxLayout * p = new QVBoxLayout( cliCard );
    p->setSpacing( 12 );

    QLabel * cliTitle = new QLabel( "Console", cliCard );
    cliTitle->setProperty( "cardTitle", true );
    p->addWidget( cliTitle );

    QLabel * promptTitle = new QLabel( "Prompt name", cliCard );
    promptTitle->setProperty( "sectionTitle", true );
    p->addWidget( promptTitle );

    QWidget     * promptRow    = new QWidget( cliCard );
    QHBoxLayout * promptLayout = new QHBoxLayout( promptRow );
    promptLayout->setContentsMargins( 0, 0, 0, 0 );
    promptLayout->setSpacing( 12 );

    m_promptEdit = new QLineEdit( promptRow );
    m_promptEdit->setFixedWidth( SETTINGSMENU_TERMINATION_W );
    m_promptEdit->setMaxLength( SETTINGSMENU_PROMPT_MAX );
    m_promptEdit->setText( promptName());
    promptLayout->addWidget( m_promptEdit );

    QPushButton * pcNameBtn = new QPushButton( "Use PC name", promptRow );
    pcNameBtn->setProperty( "secondary", true );
    promptLayout->addWidget( pcNameBtn );
    promptLayout->addStretch( 1 );
    p->addWidget( promptRow );

    QLabel * promptDesc = new QLabel( cliCard );
    promptDesc->setWordWrap( true );
    promptDesc->setTextFormat( Qt::PlainText );
    promptDesc->setText(
        "Shown before the commands typed in the CLI console. Press Enter to use it." );
    p->addWidget( promptDesc );

    connect( m_promptEdit, &QLineEdit::editingFinished, this, &SettingsMenu::applyPromptName );
    connect( pcNameBtn, &QPushButton::clicked, this, [this]()
    {
        // Empty: the name of the PC
        m_promptEdit->clear();
        applyPromptName();
    });

    // Reset card
    QGroupBox * resetCard = new QGroupBox( this );
    resetCard->setProperty( "card", true );
    resetCard->setMaximumWidth( SETTINGSMENU_CARD_MAX_W );
    page->addWidget( resetCard );

    QVBoxLayout * r = new QVBoxLayout( resetCard );
    r->setSpacing( 12 );

    QLabel * resetTitle = new QLabel( "Saved settings", resetCard );
    resetTitle->setProperty( "cardTitle", true );
    r->addWidget( resetTitle );

    QLabel * resetDesc = new QLabel( resetCard );
    resetDesc->setWordWrap( true );
    resetDesc->setText(
        "The tool remembers these settings and starts with them next time: window "
        "size and position, pop-out windows, the tree split and column widths on the "
        "Parameters page, Show only changed and Hide groups, line termination, COM baud rate and Reconnect automatically, "
        "CLI switches, prompt name, custom commands and typed commands, and PLOT window length and Y scale. It "
        "always starts on the COM page. It stores nothing it "
        "reads from a device." );
    r->addWidget( resetDesc );

    QPushButton * resetBtn = new QPushButton( "Reset to defaults", resetCard );
    resetBtn->setProperty( "secondary", true );
    r->addWidget( resetBtn, 0, Qt::AlignLeft );

    connect( resetBtn, &QPushButton::clicked, this, [this]()
    {
        if ( QMessageBox::Yes != QMessageBox::question( this, "Reset settings",
                 "Forget all saved settings and use the defaults?\n\n"
                 "The parameter view, line termination and prompt name change now. Window size, layout and "
                 "page options go back to their defaults at the next start." ))
        {
            return;
        }

        AppSettings::resetUser();

        // Tree is the default; also tells the PAR page
        m_treeBtn->setChecked( true );

        m_terminationEdit->setText( COMMON_LINE_TERMINATION_DEFAULT );
        applyTermination();

        m_promptEdit->clear();
        applyPromptName();
    });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Prompt name setting
*
* @return   Name, the one of the PC (without its domain) when never set
*/
////////////////////////////////////////////////////////////////////////////////
QString SettingsMenu::promptName(void) const
{
    const QString saved = AppSettings::value( AppSettingsKey::CliPromptName ).toString().trimmed();
    if ( !saved.isEmpty()) return saved;

    const QString pc = QSysInfo::machineHostName().section( '.', 0, 0 );
    return pc.isEmpty() ? QString( "shell" ) : pc;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Use the typed prompt name
*
* @note     Empty: the name of the PC.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void SettingsMenu::applyPromptName(void)
{
    const QString before = promptName();
    const QString typed  = m_promptEdit->text().trimmed();

    if ( typed != before ) AppSettings::setValue( AppSettingsKey::CliPromptName, typed );

    m_promptEdit->setText( promptName());
    emit promptNameChanged( promptName());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Use the typed line termination, or say why it cannot be used
*
* @note     Text that cannot be used is not saved, the last one stays in use.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void SettingsMenu::applyTermination(void)
{
    const QString    text = m_terminationEdit->text();
    QString          error;
    const QByteArray termination = CommonParseTermination( text, &error );

    if ( termination.isEmpty())
    {
        m_terminationInfo->setStyleSheet( QString( "color: %1;" ).arg( GUICOMMON_TEXT_ERROR ));
        m_terminationInfo->setText( "Not used. " + error );
        return;
    }

    const bool changed = ( termination != m_termination );

    m_termination = termination;
    AppSettings::setValue( AppSettingsKey::LineTermination, text );
    showTerminationInUse();

    if ( changed ) emit lineTerminationChanged( termination );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the bytes of the line termination in use
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void SettingsMenu::showTerminationInUse(void)
{
    m_terminationInfo->setStyleSheet( QString( "color: %1;" ).arg( GUICOMMON_TEXT_DIM ));
    m_terminationInfo->setText( "In use, bytes: " + QString::fromLatin1( m_termination.toHex( ' ' ).toUpper()));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameter view setting
*
* @return   true for the tree view (also when never set), false for the table
*/
////////////////////////////////////////////////////////////////////////////////
bool SettingsMenu::parameterTreeView(void) const
{
    return "table" != AppSettings::value( AppSettingsKey::ParameterView, "tree" ).toString();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
