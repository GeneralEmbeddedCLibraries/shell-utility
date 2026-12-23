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
#include <QPushButton>
#include <QMessageBox>

#include "core/AppSettings.h"
#include <QVBoxLayout>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Settings card width, so the descriptions keep a readable line length
#define SETTINGSMENU_CARD_MAX_W     ( 760 )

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
    QVBoxLayout * page = new QVBoxLayout( this );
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
        "Parameters page, Show only changed and Hide groups, COM baud rate and Reconnect automatically, "
        "CLI switches and custom commands, and PLOT window length and Y scale. It "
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
                 "The parameter view changes to Tree now. Window size, layout and "
                 "page options go back to their defaults at the next start." ))
        {
            return;
        }

        AppSettings::resetUser();

        // Tree is the default; also tells the PAR page
        m_treeBtn->setChecked( true );
    });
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
