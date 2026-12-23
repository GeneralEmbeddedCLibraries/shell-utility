// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      GuiCommon.cpp
*@brief     Common GUI stuff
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
#include "GuiCommon.h"

#include <QDateTime>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Variables
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Function prototypes
////////////////////////////////////////////////////////////////////////////////
static QColor readableTextOn(const QColor& bg);

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Determine readable text color for given background
*
*            	Calculates the luminance of the input background color and returns
*            	either black or white text color to ensure sufficient contrast and
*            	readability on buttons or labels.
*
* @param[in]    bg - Background color
* @return       Optimal text color (black or white)
*/
////////////////////////////////////////////////////////////////////////////////
static QColor readableTextOn(const QColor& bg)
{
    // Simple luminance check to pick black/white text for contrast
    const double L = 0.2126*bg.redF() + 0.7152*bg.greenF() + 0.0722*bg.blueF();
    return (L > 0.55) ? QColor(Qt::black) : QColor(Qt::white);
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup GUI_COMMON_API
* @{ <!-- BEGIN GROUP -->
*
* 	Following function are part of GUI Common API.
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Change push button background color
*
*            	Sets a new background color for the given QPushButton and adjusts
*            	the text color for best contrast. The original style is stored to
*            	allow later restoration. Hover and pressed states are styled
*            	consistently with the same color.
*
* @param[in]    btn     - Pointer to QPushButton to be styled
* @param[in]    color   - Desired background color
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void changePushButtonBgColor(QPushButton* btn, const QColor& color)
{
    if (!btn) return;

    // Save original stylesheet once so we can restore later
    if (!btn->property("origStyle").isValid())
        btn->setProperty("origStyle", btn->styleSheet());

    const QColor fg = readableTextOn(color);
    const QString ss =
        QStringLiteral(
            "QPushButton { background:%1; color:%2; }"
            "QPushButton:hover  { background:%1; }"
            "QPushButton:pressed{ background:%1; }"
            ).arg(color.name(QColor::HexRgb), fg.name(QColor::HexRgb));

    btn->setStyleSheet(ss);
    // Re-polish to apply dynamic change immediately
    btn->style()->unpolish(btn);
    btn->style()->polish(btn);
    btn->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Restore original push button style
*
*            	Reverts the QPushButton's appearance to its original stylesheet
*            	stored by @ref changePushButtonBgColor. If no previous style is
*            	stored, the button's style is cleared and reset to default.
*
* @param[in]    btn     - Pointer to QPushButton whose style will be restored
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void resetPushButtonBgColor(QPushButton* btn)
{
    if (!btn) return;
    const QVariant orig = btn->property("origStyle");
    btn->setStyleSheet(orig.isValid() ? orig.toString() : QString());
    btn->setProperty("origStyle", {}); // clear
    btn->style()->unpolish(btn);
    btn->style()->polish(btn);
    btn->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Icon for taking a page or plot out into its own window, or back
*
*           A window open at its top right corner with an arrow out of it, or
*           back into it. Drawn at twice the shown size for high DPI.
*
* @param[in]    back    - true: arrow back into the window
* @return       Icon
*/
////////////////////////////////////////////////////////////////////////////////
QIcon popOutIcon(const bool back)
{
    QPixmap pix( 36, 36 );
    pix.fill( Qt::transparent );

    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing );
    p.setPen( QPen( QColor( 0xe0, 0xe0, 0xe0 ), 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ));

    // Window, open at the top right corner
    p.drawPolyline( QPolygonF({ QPointF( 17, 6 ), QPointF( 6, 6 ), QPointF( 6, 30 ), QPointF( 30, 30 ), QPointF( 30, 19 ) }));

    // Arrow with its head outside (pop out) or inside (back)
    p.drawLine( QPointF( 15, 21 ), QPointF( 30, 6 ));

    if ( back )
        p.drawPolyline( QPolygonF({ QPointF( 15, 13 ), QPointF( 15, 21 ), QPointF( 23, 21 ) }));
    else
        p.drawPolyline( QPolygonF({ QPointF( 22, 6 ), QPointF( 30, 6 ), QPointF( 30, 14 ) }));

    return QIcon( pix );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Gear icon for settings buttons
*
*           Drawn instead of the U+2699 character, which is small and sits
*           high in the symbol font. Drawn at twice the shown size for high DPI.
*
* @param[in]    color   - Gear colour
* @return       Icon
*/
////////////////////////////////////////////////////////////////////////////////
QIcon settingsIcon(const QColor &color)
{
    QPixmap pix( 36, 36 );
    pix.fill( Qt::transparent );

    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing );
    p.setPen( Qt::NoPen );
    p.setBrush( color );
    p.translate( 18, 18 );

    // Teeth around the body
    for ( int i = 0; i < 8; i++ )
    {
        p.save();
        p.rotate( i * 45.0 );
        p.drawRoundedRect( QRectF( -3.5, -16.0, 7.0, 8.0 ), 1.5, 1.5 );
        p.restore();
    }
    p.drawEllipse( QPointF( 0, 0 ), 11.5, 11.5 );

    // Hole in the middle
    p.setCompositionMode( QPainter::CompositionMode_Clear );
    p.drawEllipse( QPointF( 0, 0 ), 5.0, 5.0 );

    return QIcon( pix );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Record icon: red dot to start, red square to stop
*
*           Drawn at twice the shown size for high DPI.
*
* @param[in]    stop    - True: stop icon (a recording runs)
* @return       Icon
*/
////////////////////////////////////////////////////////////////////////////////
QIcon recordIcon(const bool stop)
{
    QPixmap pix( 32, 32 );
    pix.fill( Qt::transparent );

    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing );
    p.setPen( Qt::NoPen );
    p.setBrush( QColor( GUICOMMON_TEXT_ERROR ));

    if ( stop ) p.drawRoundedRect( QRectF( 7.0, 7.0, 18.0, 18.0 ), 3.0, 3.0 );
    else        p.drawEllipse( QPointF( 16.0, 16.0 ), 11.0, 11.0 );

    return QIcon( pix );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bar colour of a PAR groupe level
*
* @param[in]    level   - 1 top groupe, 2 and 3 subgroupes
* @return       Gray, then two darker steps of it
*/
////////////////////////////////////////////////////////////////////////////////
QColor GuiCommonGroupeColor(const int level)
{
    if ( level >= 3 ) return GUICOMMON_TABLE_HEADER_COLOR_L3;
    if ( level == 2 ) return GUICOMMON_TABLE_HEADER_COLOR_L2;
    return GUICOMMON_TABLE_HEADER_COLOR;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bar height of a PAR groupe level (lower levels are lower bars)
*
* @param[in]    level   - 1 top groupe, 2 and 3 subgroupes
* @return       Height in px
*/
////////////////////////////////////////////////////////////////////////////////
int GuiCommonGroupeHeight(const int level)
{
    if ( level >= 3 ) return 28;
    if ( level == 2 ) return 30;
    return 34;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Width taken by the side rails of a row at a groupe level
*
* @param[in]    level   - Groupe level of the row (bar or parameter)
* @return       Width in px, 0 for top groupes
*/
////////////////////////////////////////////////////////////////////////////////
int GuiCommonGroupeRailsWidth(const int level)
{
    // 4 px rail, 2 px gap, one rail per subgroupe level
    return ( level >= 2 ) ? ( level - 1 ) * 6 : 0;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint the side rails of a PAR row inside a subgroupe
*
*           One 4 px rail per subgroupe level at the left edge, each in the
*           bar colour of its level, on the bar and on every parameter row
*           of the subgroupe, so it shows where a subgroupe ends.
*
* @param[in]    p       - Painter
* @param[in]    rect    - Row (first cell) rectangle
* @param[in]    level   - Groupe level of the row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void GuiCommonPaintGroupeRails(QPainter *p, const QRect &rect, const int level)
{
    for ( int l = 2; l <= level; l++ )
    {
        p->fillRect( QRect( rect.left() + ( l - 2 ) * 6, rect.top(), 4, rect.height()), GuiCommonGroupeColor( l ));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Button flash colour of an add result
*
* @param[in]    result  - GuiCommonAddResult
* @return       Success green, warning yellow or Red
*/
////////////////////////////////////////////////////////////////////////////////
QColor GuiCommonAddResultColor(const int result)
{
    switch ( result )
    {
        case eGUICOMMON_ADD_OK:     return GUICOMMON_BRAND_GREEN;
        case eGUICOMMON_ADD_EXISTS: return QColor( GUICOMMON_TEXT_WARNING );
        default:                    return GUICOMMON_BRAND_RED;
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Small icon button that takes a page into its own window
*
*           Only the button, MainWindow connects it and switches its icon.
*
* @param[in]    parent  - Parent widget
* @return       Button
*/
////////////////////////////////////////////////////////////////////////////////
QPushButton *createPopOutButton(QWidget *parent)
{
    QPushButton *btn = new QPushButton( parent );
    btn->setIcon( popOutIcon( false ));
    btn->setIconSize( QSize( 18, 18 ));
    btn->setToolTip( "Open in a separate window" );
    btn->setProperty( "iconOnly", true );
    return btn;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Suggested name of an exported file
*
*           "shell-utility_ctrl_10_34__15_12_2026.csv"
*
* @param[in]    page    - Page: "ctrl", "par", "plot", "cli"
* @param[in]    suffix  - File suffix without the dot
* @return       File name
*/
////////////////////////////////////////////////////////////////////////////////
QString GuiCommonExportFileName(const QString &page, const QString &suffix)
{
    return "shell-utility_" + page + "_" + QDateTime::currentDateTime().toString( "HH_mm__dd_MM_yyyy" ) + "." + suffix;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////


