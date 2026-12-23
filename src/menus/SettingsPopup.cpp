// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      SettingsPopup.cpp
*@brief     Small card with settings that pops up below a button
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup SETTINGSPOPUP
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "SettingsPopup.h"

#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QScreen>
#include <QVBoxLayout>

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    SettingsPopup Constructor
*
* @param[in]    title   - Card title
* @param[in]    parent  - Widget the popup belongs to (closes with its window)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
SettingsPopup::SettingsPopup(const QString &title, QWidget *parent)
    : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint)
{
    setAttribute( Qt::WA_DeleteOnClose );

    // Only the card is drawn, its rounded corners stay round
    setAttribute( Qt::WA_TranslucentBackground );

    m_card = new QGroupBox( this );
    m_card->setObjectName( "settingsPopup" );
    m_card->setProperty( "card", true );

    QLabel *titleLabel = new QLabel( title, m_card );
    titleLabel->setProperty( "sectionTitle", true );

    m_grid = new QGridLayout();
    m_grid->setHorizontalSpacing( 12 );
    m_grid->setVerticalSpacing( 8 );
    m_grid->setColumnStretch( 1, 1 );

    QVBoxLayout *cardLayout = new QVBoxLayout( m_card );
    cardLayout->setContentsMargins( 14, 10, 14, 14 );
    cardLayout->setSpacing( 10 );
    cardLayout->addWidget( titleLabel );
    cardLayout->addLayout( m_grid );

    QVBoxLayout *layout = new QVBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->addWidget( m_card );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Add a row: name on the left, field on the right
*
* @param[in]    name    - Field name
* @param[in]    field   - Field widget (reparented to the card)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void SettingsPopup::addRow(const QString &name, QWidget *field)
{
    QLabel *label = new QLabel( name, m_card );
    label->setProperty( "fieldName", true );

    const int row = m_grid->rowCount();
    m_grid->addWidget( label, row, 0 );
    m_grid->addWidget( field, row, 1 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show below the anchor (above it, or moved left, near screen edges)
*
* @param[in]    anchor  - Button the popup was opened with
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void SettingsPopup::showAt(QWidget *anchor)
{
    adjustSize();

    QPoint pos = anchor->mapToGlobal( QPoint( 0, anchor->height() + 4 ));

    const QScreen *screen = anchor->screen();
    if ( nullptr != screen )
    {
        const QRect area = screen->availableGeometry();

        if ( pos.y() + height() > area.bottom())
            pos.setY( anchor->mapToGlobal( QPoint( 0, 0 )).y() - height() - 4 );

        pos.setX( qBound( area.left(), pos.x(), area.right() - width()));
    }

    move( pos );
    show();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
