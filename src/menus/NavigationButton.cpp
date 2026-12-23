// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      NavigationButton.cpp
*@brief     Page button of the navigation column, an icon
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup NAVIGATIONBUTTON
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "NavigationButton.h"

#include <QPainter>

#include "GuiCommon.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Button, tile of the shown page and icon, in px
#define NAVIGATIONBUTTON_WIDTH      ( 56 )
#define NAVIGATIONBUTTON_HEIGHT     ( 50 )
#define NAVIGATIONBUTTON_TILE       ( 40 )
#define NAVIGATIONBUTTON_ICON       ( 26 )
#define NAVIGATIONBUTTON_BADGE_H    ( 16 )

constexpr QColor NAVIGATIONBUTTON_BG(     0x30, 0x30, 0x31 );   // Navigation column
constexpr QColor NAVIGATIONBUTTON_ACTIVE( 0x48, 0x48, 0x4a );   // Tile of the shown page

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    NavigationButton constructor
*
* @param[in]    parent  - Parent widget
*/
////////////////////////////////////////////////////////////////////////////////
NavigationButton::NavigationButton(QWidget *parent)
    : QPushButton(parent)
{
    // Repaint when the mouse enters or leaves
    setAttribute( Qt::WA_Hover );
    setSizePolicy( QSizePolicy::Fixed, QSizePolicy::Fixed );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Size of the button, the same for all
*
* @return   Size
*/
////////////////////////////////////////////////////////////////////////////////
QSize NavigationButton::sizeHint(void) const
{
    return QSize( NAVIGATIONBUTTON_WIDTH, NAVIGATIONBUTTON_HEIGHT );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Smallest size, the button does not shrink
*
* @return   Size
*/
////////////////////////////////////////////////////////////////////////////////
QSize NavigationButton::minimumSizeHint(void) const
{
    return sizeHint();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the icon and the name of the page
*
* @param[in]    iconFile    - White icon with transparent background
* @param[in]    name        - Page name, shown as tooltip
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void NavigationButton::setPage(const QString &iconFile, const QString &name)
{
    m_icon = QPixmap( iconFile );
    setToolTip( name );
    setAccessibleName( name );
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mark the button of the shown page
*
* @param[in]    active  - The page of this button is shown
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void NavigationButton::setActive(const bool active)
{
    m_active = active;
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show a count in the badge
*
* @param[in]    count   - Number to show, 0 for no badge
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void NavigationButton::setCount(const int count)
{
    if ( count == m_count ) return;

    m_count = count;
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show a green dot, e.g. update available
*
* @param[in]    shown   - Dot is shown
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void NavigationButton::setDot(const bool shown)
{
    m_dot = shown;
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Draw the tile, the icon and the badge
*
* @param[in]    event   - Paint event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void NavigationButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED( event );

    QPainter p( this );
    p.setRenderHints( QPainter::Antialiasing | QPainter::SmoothPixmapTransform );
    p.fillRect( rect(), NAVIGATIONBUTTON_BG );

    QRectF tile( 0, 0, NAVIGATIONBUTTON_TILE, NAVIGATIONBUTTON_TILE );
    tile.moveCenter( QRectF( rect()).center());

    if ( m_active )
    {
        p.setPen( Qt::NoPen );
        p.setBrush( NAVIGATIONBUTTON_ACTIVE );
        p.drawRoundedRect( tile, 6, 6 );
    }

    // Tint the white icon at the resolution of the screen
    const qreal ratio = devicePixelRatioF();
    QPixmap     icon  = m_icon.scaledToHeight( qRound( NAVIGATIONBUTTON_ICON * ratio ), Qt::SmoothTransformation );
    {
        QPainter tint( &icon );
        tint.setCompositionMode( QPainter::CompositionMode_SourceIn );
        QColor color = ( m_active || underMouse()) ? QColor( Qt::white ) : GUICOMMON_BRAND_GRAY_DIM;
        if ( !isEnabled()) color = GUICOMMON_BRAND_GRAY;
        tint.fillRect( icon.rect(), color );
    }
    icon.setDevicePixelRatio( ratio );
    p.drawPixmap( QPointF( tile.center().x() - NAVIGATIONBUTTON_ICON / 2.0, tile.center().y() - NAVIGATIONBUTTON_ICON / 2.0 ), icon );

    if (( m_count <= 0 ) && !m_dot ) return;

    // Badge at the lower right corner of the tile, set off by a rim
    QFont font( GUICOMMON_FONT_FAMILY );
    font.setPixelSize( 11 );
    font.setBold( true );
    p.setFont( font );

    const QString text  = ( m_count > 0 ) ? QString::number( m_count ) : QString();
    const qreal   h     = text.isEmpty() ? 10.0 : NAVIGATIONBUTTON_BADGE_H;
    const qreal   w     = text.isEmpty() ? h : qMax( h, p.fontMetrics().horizontalAdvance( text ) + 8.0 );
    const QRectF  badge( tile.right() - w + 2, tile.bottom() - h + 1, w, h );

    p.setPen( QPen( m_active ? NAVIGATIONBUTTON_ACTIVE : NAVIGATIONBUTTON_BG, 2 ));
    p.setBrush( text.isEmpty() ? GUICOMMON_BRAND_GREEN : GUICOMMON_BRAND_ACCENT );
    p.drawRoundedRect( badge.adjusted( -1, -1, 1, 1 ), h / 2 + 1, h / 2 + 1 );

    p.setPen( Qt::white );
    p.drawText( badge, Qt::AlignCenter, text );
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
