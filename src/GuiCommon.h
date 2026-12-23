// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      GuiCommon.h
*@brief     Common GUI
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup GUICOMMON_API
* @{ <!-- BEGIN GROUP -->
*
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef GUICOMMON_H
#define GUICOMMON_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPushButton>
#include <QStyle>

class QPainter;

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Colours, the same as in style.css
constexpr QColor GUICOMMON_BRAND_ACCENT(        0x29, 0x7a, 0xa0 );   // Accent: button blue of VS Code
constexpr QColor GUICOMMON_BRAND_ACCENT_LIGHT(  0x35, 0x90, 0xb8 );   // Accent hover
constexpr QColor GUICOMMON_BRAND_ACCENT_DARK(   0x1f, 0x41, 0x50 );   // Selection, accent disabled
constexpr QColor GUICOMMON_BRAND_GRAY(        0x6a, 0x6a, 0x6c );   // Gray
constexpr QColor GUICOMMON_BRAND_GRAY_DIM(    0x9d, 0x9d, 0x9d );   // Gray dim: dim text
constexpr QColor GUICOMMON_BRAND_GRAY_LIGHT(  0xe7, 0xe7, 0xe7 );   // Gray light: text
constexpr QColor GUICOMMON_BRAND_RED(         0xe0, 0x24, 0x24 );   // Failed, device lost
constexpr QColor GUICOMMON_BRAND_GREEN(       0x1f, 0x9d, 0x4d );   // Done, connected, streaming

// Normal table forground color
constexpr QColor GUICOMMON_TABLE_FG_NORMAL = GUICOMMON_BRAND_GRAY_LIGHT;

// Table row stripes: the card and page surfaces, so light text stands out
// (COM ports, PAR tree and table, PLOT channels)
constexpr QColor GUICOMMON_TABLE_BG_ODD( 0x25, 0x25, 0x26 );
constexpr QColor GUICOMMON_TABLE_BG_EVEN( 0x1e, 0x1e, 0x1e );

// Font, embedded in the resources (loaded in main.cpp).
// Bold and italic of this family resolve to the embedded Bold and Italic
// faces. Also the family name in style.css.
constexpr const char *GUICOMMON_FONT_FAMILY = "Montserrat";

// Selected table background line color (neutral, not to be confused with the group bars)
constexpr QColor GUICOMMON_TABLE_BG_SEL( 0x5a, 0x5a, 0x5c );

// Selected table foreground line color
constexpr QColor GUICOMMON_TABLE_FG_SEL( 0xff, 0xff, 0xff );

// Current row (the selected parameter in the PAR tree and table): accent dark
// with an accent edge at its left end, GUICOMMON_TABLE_EDGE_W px wide
constexpr QColor GUICOMMON_TABLE_BG_CURRENT   = GUICOMMON_BRAND_ACCENT_DARK;
constexpr QColor GUICOMMON_TABLE_EDGE_CURRENT = GUICOMMON_BRAND_ACCENT;
#define GUICOMMON_TABLE_EDGE_W      ( 3 )

// Dim text in the current row (ID, unit): lighter than Gray dim on accent dark
constexpr QColor GUICOMMON_TABLE_FG_CURRENT_DIM( 0xcc, 0xcc, 0xcc );

// Changed (not yet stored) value foreground color. The accent itself is too
// dark for text
constexpr QColor GUICOMMON_TABLE_FG_CHANGED( 0x62, 0xb6, 0xd9 );

// Row feedback background colors (dark tints, readable with normal foreground)
constexpr QColor GUICOMMON_TABLE_BG_SUCCESS( 0x1e, 0x5a, 0x2e );
constexpr QColor GUICOMMON_TABLE_BG_WARNING( 0x6b, 0x55, 0x12 );
constexpr QColor GUICOMMON_TABLE_BG_ERROR(   0x6e, 0x20, 0x20 );

// Selected tabče line font
const QFont GUICOMMON_TABLE_FONT_SEL( GUICOMMON_FONT_FAMILY, 12, QFont::Bold, false );

// Normal table line font
// NOTE: QFont doesn't have a constexpr constructor!
const QFont GUICOMMON_TABLE_FONT_NORMAL( GUICOMMON_FONT_FAMILY, 12, QFont::Normal, false );

// Italic table line font
// NOTE: QFont doesn't have a constexpr constructor!
const QFont GUICOMMON_TABLE_FONT_ITALIC( GUICOMMON_FONT_FAMILY, 12, QFont::Normal, true );

// Header (group) table line background color: the accent darker, so the
// bars do not compete with the buttons
constexpr QColor GUICOMMON_TABLE_HEADER_COLOR( 0x1b, 0x50, 0x69 );

// Subgroupe bars (PAR, level 2 and 3): darker steps of the accent, so the
// level reads by brightness, not only by indent; also their side rails
constexpr QColor GUICOMMON_TABLE_HEADER_COLOR_L2( 0x17, 0x40, 0x54 );
constexpr QColor GUICOMMON_TABLE_HEADER_COLOR_L3( 0x14, 0x33, 0x42 );

// Status/info text colors (CSS); success and warning stay green and amber,
// the brand has no colours for them
constexpr const char *GUICOMMON_TEXT_NORMAL  = "#e7e7e7";
constexpr const char *GUICOMMON_TEXT_DIM     = "#9d9d9d";
constexpr const char *GUICOMMON_TEXT_SUCCESS = "#53c653";
constexpr const char *GUICOMMON_TEXT_WARNING = "#e5c07b";
constexpr const char *GUICOMMON_TEXT_ERROR   = "#f14c4c";

////////////////////////////////////////////////////////////////////////////////
//  Functions
////////////////////////////////////////////////////////////////////////////////
void changePushButtonBgColor(QPushButton* btn, const QColor& color);
void resetPushButtonBgColor(QPushButton* btn);
QIcon        popOutIcon         (const bool back);
QIcon        settingsIcon       (const QColor &color);
QIcon        recordIcon         (const bool stop);
QPushButton *createPopOutButton (QWidget *parent);

// PAR groupe levels 1..3: bar colour, bar height, left rails of subgroupes
QColor       GuiCommonGroupeColor    (const int level);
int          GuiCommonGroupeHeight   (const int level);
int          GuiCommonGroupeRailsWidth (const int level);
void         GuiCommonPaintGroupeRails (QPainter *p, const QRect &rect, const int level);

/**
 * @brief Result of adding something to another page (PLOT watch, CTRL),
 *        shown as a button flash (GuiCommonAddResultColor)
 */
enum GuiCommonAddResult
{
    eGUICOMMON_ADD_OK = 0,      /**< Added (or removed as asked): green */
    eGUICOMMON_ADD_EXISTS,      /**< Already there, nothing changed: yellow */
    eGUICOMMON_ADD_FAILED,      /**< Not added, e.g. watch full: red */
};

QColor       GuiCommonAddResultColor (const int result);

// Suggested name of exported files: "shell-utility_<page>_<hh>_<mm>__<dd>_<MM>_<yyyy>.<suffix>"
QString      GuiCommonExportFileName  (const QString &page, const QString &suffix);

#endif // GUICOMMON_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

