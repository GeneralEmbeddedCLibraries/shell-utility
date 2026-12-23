// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ParTreeView.cpp
*@brief     PAR page tree view: parameter groupes and a detail panel
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup PARTREEVIEW
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "ParTreeView.h"
#include "GuiCommon.h"
#include "core/AppSettings.h"
#include "core/ParameterGroupes.h"

#include <QClipboard>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QRegularExpressionValidator>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainterPath>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QStyleOptionSlider>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <cmath>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 * @brief Tree columns
 */
typedef enum
{
    eParTree_Name = 0,          /**<ID and name, spans the row on groupes */
    eParTree_Value,             /**<Value or switch */
    eParTree_Unit,              /**<Unit */
    eParTree_Range,             /**<Position of the value in min..max, default mark */
    eParTree_Buttons,           /**<Empty, room for expand/collapse all in the title */

    eParTreeNumOf,
} ParTreeCol_t;

// Item data (column 0): parameter ID, empty on groupes
#define PARTREE_ID_ROLE         ( Qt::UserRole )

// Groupe name (groupe items)
#define PARTREE_GROUPE_ROLE     ( Qt::UserRole + 1 )

// Row flash colour after a read or write, invalid when none
#define PARTREE_FLASH_ROLE      ( Qt::UserRole + 2 )

// Odd stripe (parameter items), restarts at each groupe like the table
#define PARTREE_ODD_ROLE        ( Qt::UserRole + 3 )

// Parameter count text of a groupe
#define PARTREE_COUNT_ROLE      ( Qt::UserRole + 4 )

// Shown name of a groupe (last path element; PARTREE_GROUPE_ROLE is the key)
#define PARTREE_NAME_ROLE       ( Qt::UserRole + 5 )

// Groupe level 1..3, on groupes and on their parameters
#define PARTREE_LEVEL_ROLE      ( Qt::UserRole + 6 )

// Subgroupes and their parameters are indented this much per level
#define PARTREE_LEVEL_INDENT    ( 20 )

// Number of changed parameters below a groupe (groupe items)
#define PARTREE_CHANGED_ROLE    ( Qt::UserRole + 7 )

// Groupe blocks: every top groupe is a rounded block with a header; blocks
// are this far apart, subgroupes are headings inside the block
#define PARTREE_BLOCK_GAP       ( 8 )
#define PARTREE_BLOCK_RADIUS    ( 6 )
#define PARTREE_TOP_HEIGHT      ( 34 )
#define PARTREE_SUB_HEIGHT      ( 28 )

// Round fold arrow at the right end of every groupe header: the only place
// that opens and closes a groupe
#define PARTREE_ARROW_SIZE      ( 26 )

// Row heights, the same as the PAR table
#define PARTREE_ROW_HEIGHT      ( 28 )

// Parameters are indented below their groupe bar
#define PARTREE_INDENT          ( 20 )

// Font size (pt) of the parameter count on groupe bars (table text is 12)
#define PARTREE_COUNT_FONT_PT   ( 10 )

// The unit column fits at least this text (6 characters)
#define PARTREE_UNIT_MIN_TEXT   "ABCDEF"

// Slider: most steps of an integer parameter, widest float range,
// steps a float range is divided into
#define PARTREE_SLIDER_MAX_STEPS        ( 10000 )
#define PARTREE_SLIDER_MAX_FLOAT_RANGE  ( 10000.0 )
#define PARTREE_SLIDER_FLOAT_STEPS      ( 1000.0 )

// Keys and clicks on the slider groove write after this pause
#define PARTREE_SLIDER_WRITE_MS ( 300 )

// Write, Set to default and Read flash this long with the response
#define PARTREE_BUTTON_FLASH_MS ( 2000 )

// Range bar groove: the hover gray, it stays visible on both row stripes
// (#3c3c3c disappeared on the light stripe)
constexpr QColor PARTREE_BAR_GROOVE( 0x4a, 0x4a, 0x4a );

// Line between groupe bars, the same as the PAR table
constexpr QColor PARTREE_GROUPE_SEPARATOR( 0x1e, 0x1e, 0x1e );

// Groupe blocks: border, header of an open (accent) and a closed block
// (darker), subgroupe heading text and guide lines per level
constexpr QColor PARTREE_BLOCK_BORDER( 0x2d, 0x2d, 0x30 );
constexpr QColor PARTREE_TOP_OPEN   = GUICOMMON_TABLE_HEADER_COLOR;
constexpr QColor PARTREE_TOP_CLOSED = GUICOMMON_TABLE_HEADER_COLOR_L2;
constexpr QColor PARTREE_SUB_TEXT( 0xcc, 0xcc, 0xcc );
constexpr QColor PARTREE_SUB_LINE( 0x3c, 0x3c, 0x3c );
constexpr QColor PARTREE_GUIDE_L2( 0x3c, 0x3c, 0x3c );
constexpr QColor PARTREE_GUIDE_L3( 0x33, 0x33, 0x35 );

// Bit cell of a 0 in the BIN detail (apart from the card background)
constexpr QColor PARTREE_BITS_ZERO_BG( 0x3a, 0x3a, 0x3d );

// Bits in the detail card (Display as BIN): a cell per bit, 4 per nibble,
// below them a line with the bit numbers and the hex digit
#define PARTREE_BITS_CELL_W     ( 18 )
#define PARTREE_BITS_CELL_H     ( 22 )
#define PARTREE_BITS_CELL_GAP   ( 2 )
#define PARTREE_BITS_NIBBLE_W   ( 4 * PARTREE_BITS_CELL_W + 3 * PARTREE_BITS_CELL_GAP )
#define PARTREE_BITS_NIBBLE_GAP ( 10 )
#define PARTREE_BITS_ROW_H      ( PARTREE_BITS_CELL_H + 18 )
#define PARTREE_BITS_ROW_GAP    ( 6 )

// Byte array in the detail card. Bytes: a hex tile per byte, its index below,
// 4 tiles (a 32-bit word) side by side. Bits: a row per byte with its index,
// hex, the bit cells above (two nibbles) and its bit range.
#define PARTREE_BYTES_TILE_W    ( 30 )
#define PARTREE_BYTES_TILE_GAP  ( 4 )
#define PARTREE_BYTES_WORD_W    ( 4 * PARTREE_BYTES_TILE_W + 3 * PARTREE_BYTES_TILE_GAP )
#define PARTREE_BYTES_WORD_GAP  ( 14 )
#define PARTREE_BYTES_ROW_H     ( PARTREE_BITS_CELL_H + 16 )
#define PARTREE_BYTES_ROW_GAP   ( 6 )
#define PARTREE_BYTES_INDEX_W   ( 30 )
#define PARTREE_BYTES_HEX_X     ( PARTREE_BYTES_INDEX_W + 10 )
#define PARTREE_BYTES_CELLS_X   ( PARTREE_BYTES_HEX_X + 34 )
#define PARTREE_BYTES_RANGE_X   ( PARTREE_BYTES_CELLS_X + 2 * PARTREE_BITS_NIBBLE_W + PARTREE_BITS_NIBBLE_GAP + 12 )
#define PARTREE_BYTES_BITROW_H  ( PARTREE_BITS_CELL_H + 4 )

// The value column widens for a HEX/BIN text only as far as the names keep
// this width after their offset
#define PARTREE_NAME_MIN_W      ( 100 )

// Width of the value column until the user changes it
#define PARTREE_VALUE_W         ( 140 )

// Range column at start, px; it is hidden while names have less than PARTREE_NAME_RANGE_W
#define PARTREE_RANGE_W         ( 130 )
#define PARTREE_NAME_RANGE_W    ( 160 )


////////////////////////////////////////////////////////////////////////////////
// Function prototypes
////////////////////////////////////////////////////////////////////////////////
static bool    ParTreeView_IsChanged (const Parameter &par);
static QString ParTreeView_Number    (const float value);
static QString ParTreeView_WithUnit  (const QString &text, const QString &unit);

/**
 *  Word-wrapped label that sets its own height from its width (string and
 *  byte array value in the detail card): a layout in a scroll area ignores
 *  height for width, as for ParTreeView_Bits
 */
class ParTreeView_WrapLabel : public QLabel
{
public:
    using QLabel::QLabel;

    // Height for the current width, after a new text
    void fit(void)
    {
        const int h = heightForWidth( width());
        if (( h > 0 ) && ( h != height())) setFixedHeight( h );
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent( event );
        fit();
    }
};

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameter value differs from its default (RW only, as in the table)
*
* @param[in]    par     - Parameter
* @return   true if changed
*/
////////////////////////////////////////////////////////////////////////////////
static bool ParTreeView_IsChanged(const Parameter &par)
{
    return par.isValid() && par.isChanged() && par.getAccess();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Limit or default as shown (same format as the PAR info line)
*
* @param[in]    value   - Value
* @return   Text
*/
////////////////////////////////////////////////////////////////////////////////
static QString ParTreeView_Number(const float value)
{
    return QString::number( value );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Append a unit to a value text
*
* @param[in]    text    - Value text
* @param[in]    unit    - Unit, may be empty
* @return   Text with unit
*/
////////////////////////////////////////////////////////////////////////////////
static QString ParTreeView_WithUnit(const QString &text, const QString &unit)
{
    return unit.isEmpty() ? text : ( text + " " + unit );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Top groupe a row belongs to
*
* @param[in]    index   - Row (column 0)
* @return   Its top-level ancestor (the row itself on a top groupe)
*/
////////////////////////////////////////////////////////////////////////////////
static QModelIndex ParTreeView_TopIndex(QModelIndex index)
{
    while ( index.parent().isValid()) index = index.parent();
    return index;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    A top groupe header has the block gap above it (not the first)
*
* @param[in]    index   - Groupe row (column 0)
* @return   true for a top groupe after the first
*/
////////////////////////////////////////////////////////////////////////////////
static bool ParTreeView_HasGap(const QModelIndex &index)
{
    return !index.parent().isValid() && ( index.row() > 0 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Is a row the last shown row of its groupe block
*
* @param[in]    tree    - Tree
* @param[in]    index   - Row (column 0)
* @return   true if the next shown row is in another block, or none follows
*/
////////////////////////////////////////////////////////////////////////////////
static bool ParTreeView_IsLastInBlock(const QTreeView *tree, const QModelIndex &index)
{
    if ( nullptr == tree ) return false;

    const QModelIndex below = tree->indexBelow( index );

    return !below.isValid() || ( ParTreeView_TopIndex( below ) != ParTreeView_TopIndex( index ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Outline of a row's part of its groupe block
*
*           The block spans the viewport width. Top or bottom corners are
*           round only at the block's first or last row; elsewhere the
*           outline runs past the row, so only the side borders show.
*
* @param[in]    box     - Row area of the block (without the gap)
* @param[in]    width   - Viewport width
* @param[in]    top     - Round top corners
* @param[in]    bottom  - Round bottom corners
* @return   Path
*/
////////////////////////////////////////////////////////////////////////////////
static QPainterPath ParTreeView_BlockPath(const QRect &box, const int width, const bool top, const bool bottom)
{
    const qreal past = 3.0 * PARTREE_BLOCK_RADIUS;
    const qreal y0   = top    ? box.top() + 0.5                 : box.top() - past;
    const qreal y1   = bottom ? box.top() + box.height() - 0.5 : box.top() + box.height() + past;

    QPainterPath path;
    path.addRoundedRect( QRectF( 0.5, y0, width - 1.0, y1 - y0 ), PARTREE_BLOCK_RADIUS, PARTREE_BLOCK_RADIUS );
    return path;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Fold arrow area of a groupe header
*
* @param[in]    box     - Header area (without the gap)
* @param[in]    width   - Viewport width
* @return   Square at the right end, centred vertically
*/
////////////////////////////////////////////////////////////////////////////////
static QRect ParTreeView_ArrowRect(const QRect &box, const int width)
{
    return QRect( width - 6 - PARTREE_ARROW_SIZE, box.center().y() - PARTREE_ARROW_SIZE / 2 + 1,
                  PARTREE_ARROW_SIZE, PARTREE_ARROW_SIZE );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    X of the guide line of a subgroupe level (8 px left of its IDs)
*
* @param[in]    level   - Subgroupe level 2 or 3
* @return   X from the row's left edge
*/
////////////////////////////////////////////////////////////////////////////////
static int ParTreeView_GuideX(const int level)
{
    return PARTREE_INDENT - 8 + PARTREE_LEVEL_INDENT * ( level - 1 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint the guide lines of subgroupe levels 2..toLevel down a row
*
* @param[in]    p       - Painter
* @param[in]    row     - Row rect
* @param[in]    toLevel - Deepest level whose line runs through the row
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
static void ParTreeView_PaintGuides(QPainter *p, const QRect &row, const int toLevel)
{
    for ( int level = 2; level <= toLevel; level++ )
    {
        p->fillRect( QRect( ParTreeView_GuideX( level ), row.top(), 2, row.height()),
                     ( level >= 3 ) ? PARTREE_GUIDE_L3 : PARTREE_GUIDE_L2 );
    }
}

////////////////////////////////////////////////////////////////////////////////
/**
 *  Paints the tree rows: every top groupe a rounded block with a header,
 *  subgroupes headings inside it (indented, with guide lines), parameter
 *  rows with ID, name, value, unit and range bar.
 */
class ParTreeView_Delegate : public QStyledItemDelegate
{
public:
    explicit ParTreeView_Delegate(ParTreeView *view)
        : QStyledItemDelegate( view )
        , m_view( view )
    {
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const bool groupe = index.siblingAtColumn( eParTree_Name ).data( PARTREE_ID_ROLE ).toString().isEmpty();

        // Top groupe headers (with the gap to the block above), lower
        // subgroupe headings, parameter rows
        const QModelIndex first = index.siblingAtColumn( eParTree_Name );
        const int         level = first.data( PARTREE_LEVEL_ROLE ).toInt();

        int height = PARTREE_ROW_HEIGHT;
        if ( groupe ) height = ( level <= 1 ) ? PARTREE_TOP_HEIGHT + ( ParTreeView_HasGap( first ) ? PARTREE_BLOCK_GAP : 0 )
                                              : PARTREE_SUB_HEIGHT;

        return QSize( QStyledItemDelegate::sizeHint( option, index ).width(), height );
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QModelIndex first = index.siblingAtColumn( eParTree_Name );
        const QString     id    = first.data( PARTREE_ID_ROLE ).toString();

        p->save();
        p->setRenderHint( QPainter::Antialiasing );

        if ( id.isEmpty())
        {
            paintGroupe( p, option, index );
        }
        else
        {
            const Parameter * par = m_view->parameter( id );

            if ( nullptr != par )
            {
                paintParameter( p, option, index, *par );
            }
        }

        p->restore();
    }

private:
    ParTreeView * m_view;

    void paintGroupe(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const
    {
        // Spans the row (first column spanned): painted once
        if ( eParTree_Name != index.column()) return;

        const QModelIndex first   = index.siblingAtColumn( eParTree_Name );
        const QTreeView * tree    = qobject_cast<const QTreeView *>( option.widget );
        const int         width   = ( nullptr != tree ) ? tree->viewport()->width() : option.rect.right() + 1;
        const int         level   = qMax( 1, first.data( PARTREE_LEVEL_ROLE ).toInt());
        const bool        open    = ( nullptr != tree ) && tree->isExpanded( first ) && first.model()->hasChildren( first );
        const bool        last    = ParTreeView_IsLastInBlock( tree, first );
        const bool        top     = ( level <= 1 );
        const QRect       row( 0, option.rect.top(), width, option.rect.height());
        const QRect       box     = row.adjusted( 0, ( top && ParTreeView_HasGap( first )) ? PARTREE_BLOCK_GAP : 0, 0, 0 );
        const QPainterPath path   = ParTreeView_BlockPath( box, width, top, last );

        // Block part: a Gray header (darker when closed) or the block
        // background with a line above the subgroupe heading
        p->save();
        p->setClipRect( row );
        p->setClipPath( path, Qt::IntersectClip );
        p->fillRect( box, top ? ( open ? PARTREE_TOP_OPEN : PARTREE_TOP_CLOSED ) : GUICOMMON_TABLE_BG_EVEN );
        if ( !top )
        {
            p->fillRect( QRect( 0, box.top(), width, 1 ), PARTREE_BLOCK_BORDER );
            ParTreeView_PaintGuides( p, box, level - 1 );
        }
        p->restore();

        p->save();
        p->setClipRect( row );
        p->setPen( QPen( PARTREE_BLOCK_BORDER, 1.0 ));
        p->setBrush( Qt::NoBrush );
        p->drawPath( path );
        p->restore();

        // Fold arrow: round hover, points down when open (accent on subgroupes)
        const QRect arrow = ParTreeView_ArrowRect( box, width );
        if ( m_view->isArrowHovered( first ))
        {
            p->setPen( Qt::NoPen );
            p->setBrush( top ? QColor( 255, 255, 255, 36 ) : QColor( PARTREE_SUB_LINE ));
            p->drawEllipse( arrow );
        }

        const QColor arrowColor = top ? GUICOMMON_TABLE_FG_SEL : ( open ? GUICOMMON_TABLE_FG_CHANGED : PARTREE_SUB_TEXT );
        const qreal  half       = 4.0;
        const qreal  dir        = open ? 1.0 : -1.0;
        const QPointF c         = QRectF( arrow ).center();
        p->setPen( QPen( arrowColor, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ));
        p->setBrush( Qt::NoBrush );
        p->drawPolyline( QPolygonF({ c + QPointF( -half, -dir * half / 2 ), c + QPointF( 0, dir * half / 2 ),
                                     c + QPointF( half, -dir * half / 2 ) }));

        // Count chip left of the arrow, a dot when values changed
        // (white on the header, light blue has too little contrast there)
        static const QFont countFont( GUICOMMON_FONT_FAMILY, PARTREE_COUNT_FONT_PT, QFont::Normal, false );
        const QFontMetrics countFm( countFont );
        const QString      count   = first.data( PARTREE_COUNT_ROLE ).toString();
        const int          chipW   = countFm.horizontalAdvance( count ) + 16;
        const int          chipH   = countFm.height() + 4;
        const QRectF       chip( arrow.left() - 6 - chipW, box.center().y() - chipH / 2.0 + 1, chipW, chipH );

        p->setPen( Qt::NoPen );
        p->setBrush( top ? QColor( 0, 0, 0, 64 ) : QColor( PARTREE_BLOCK_BORDER ));
        p->drawRoundedRect( chip, chipH / 2.0, chipH / 2.0 );
        p->setFont( countFont );
        p->setPen( GUICOMMON_TABLE_FG_NORMAL );
        p->drawText( chip, Qt::AlignCenter, count );

        qreal textEnd = chip.left() - 8;
        if ( first.data( PARTREE_CHANGED_ROLE ).toInt() > 0 )
        {
            p->setPen( Qt::NoPen );
            p->setBrush( top ? GUICOMMON_TABLE_FG_SEL : GUICOMMON_TABLE_FG_CHANGED );
            p->drawEllipse( QRectF( chip.left() - 13, chip.center().y() - 3.5, 7, 7 ));
            textEnd = chip.left() - 19;
        }

        // Name: bold on the header; subgroupes in capitals, indented to their
        // parameters' IDs, level 3 smaller and dimmer, a line up to the chip
        const QString name = first.data( PARTREE_NAME_ROLE ).toString();
        if ( top )
        {
            const QRect nameRect( 12, box.top(), qMax( 0, int( textEnd ) - 12 ), box.height());
            p->setFont( GUICOMMON_TABLE_FONT_SEL );
            p->setPen( GUICOMMON_TABLE_FG_SEL );
            p->drawText( nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                         QFontMetrics( GUICOMMON_TABLE_FONT_SEL ).elidedText( name, Qt::ElideRight, nameRect.width()));
            return;
        }

        QFont subFont( GUICOMMON_FONT_FAMILY, ( level >= 3 ) ? 8 : 10, QFont::Bold );
        subFont.setCapitalization( QFont::AllUppercase );
        subFont.setLetterSpacing( QFont::AbsoluteSpacing, 0.6 );
        const QFontMetrics subFm( subFont );

        const int   x       = ParTreeView_GuideX( level ) + 8;
        const int   avail   = qMax( 0, int( textEnd ) - x );
        const QString shown = subFm.elidedText( name, Qt::ElideRight, avail );
        const int   textW   = subFm.horizontalAdvance( shown );

        p->setFont( subFont );
        p->setPen( ( level >= 3 ) ? GUICOMMON_BRAND_GRAY_DIM : PARTREE_SUB_TEXT );
        p->drawText( QRect( x, box.top(), avail, box.height()), Qt::AlignLeft | Qt::AlignVCenter, shown );

        const int lineX0 = x + textW + 10;
        const int lineX1 = int( textEnd ) - 2;
        if ( lineX1 > lineX0 )
            p->fillRect( QRect( lineX0, box.center().y() + 1, lineX1 - lineX0, 1 ),
                         ( level >= 3 ) ? PARTREE_BLOCK_BORDER : PARTREE_SUB_LINE );
    }

    void paintParameter(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index, const Parameter &par) const
    {
        // Selection from the view: the option does not always carry State_Selected
        const QModelIndex first    = index.siblingAtColumn( eParTree_Name );
        const QTreeView * tree     = qobject_cast<const QTreeView *>( option.widget );
        const bool        selected = ( option.state & QStyle::State_Selected )
                                  || (( nullptr != tree ) && tree->selectionModel()->isSelected( first ));
        const bool        rw       = par.getAccess();

        // Stripe inside the groupe block; flash or selection (accent dark with
        // an accent edge) only from the indent of the parameter's own subgroupe
        const int    level   = qMax( 1, first.data( PARTREE_LEVEL_ROLE ).toInt());
        const int    width   = ( nullptr != tree ) ? tree->viewport()->width() : option.rect.right() + 1;
        const bool   inBlock = first.parent().isValid();       // Not with Hide groups
        const QRect  row( 0, option.rect.top(), width, option.rect.height());
        const QColor stripe  = first.data( PARTREE_ODD_ROLE ).toBool() ? GUICOMMON_TABLE_BG_ODD : GUICOMMON_TABLE_BG_EVEN;

        QColor highlight;
        const QVariant flash = first.data( PARTREE_FLASH_ROLE );
        if ( flash.isValid())  highlight = flash.value<QColor>();
        else if ( selected )   highlight = GUICOMMON_TABLE_BG_CURRENT;

        // Starts on the subgroupe's own guide line: the accent edge takes its
        // place, outer guide lines stay visible
        const int    x0      = ( inBlock && ( level > 1 )) ? ParTreeView_GuideX( level ) : 0;
        const QRect  hiRect( x0, row.top(), width - x0, row.height());

        QPainterPath path;
        if ( inBlock ) path = ParTreeView_BlockPath( row, width, false, ParTreeView_IsLastInBlock( tree, first ));

        p->save();
        p->setClipRect( option.rect );
        if ( inBlock ) p->setClipPath( path, Qt::IntersectClip );
        p->fillRect( option.rect, stripe );
        if ( inBlock ) ParTreeView_PaintGuides( p, row, level );
        if ( highlight.isValid()) p->fillRect( hiRect, highlight );
        if ( selected && !flash.isValid())
            p->fillRect( QRect( x0, row.top(), GUICOMMON_TABLE_EDGE_W, row.height()), GUICOMMON_TABLE_EDGE_CURRENT );
        p->restore();

        if ( inBlock )
        {
            p->save();
            p->setClipRect( option.rect );
            p->setPen( QPen( PARTREE_BLOCK_BORDER, 1.0 ));
            p->setBrush( Qt::NoBrush );
            p->drawPath( path );
            p->restore();
        }

        const QColor normal = selected ? GUICOMMON_TABLE_FG_SEL : GUICOMMON_TABLE_FG_NORMAL;
        const QColor dim    = selected ? GUICOMMON_TABLE_FG_CURRENT_DIM : GUICOMMON_BRAND_GRAY_DIM;
        const QRect  r      = option.rect.adjusted( 8, 0, -8, 0 );
        const QFontMetrics fm( GUICOMMON_TABLE_FONT_NORMAL );

        p->setFont( GUICOMMON_TABLE_FONT_NORMAL );

        switch ( index.column())
        {
            case eParTree_Name:
            {
                // ID and name indented by level; names of one level start
                // at the same x (m_view->nameOffset + indent), whatever the ID
                const int     ind = PARTREE_LEVEL_INDENT * qMax( 0, first.data( PARTREE_LEVEL_ROLE ).toInt() - 1 );
                const QRect   nr  = r.adjusted( PARTREE_INDENT - 8 + ind, 0, 0, 0 );
                const QRect   tr  = r.adjusted( m_view->nameOffset() + ind, 0, 0, 0 );

                p->setPen( dim );
                p->drawText( nr, Qt::AlignLeft | Qt::AlignVCenter, par.getId());

                p->setPen( normal );
                p->drawText( tr, Qt::AlignLeft | Qt::AlignVCenter,
                             fm.elidedText( par.getName(), Qt::ElideRight, qMax( 0, tr.width())));
                break;
            }

            case eParTree_Value:
            {
                // Values white, RW bold, read-only not bold; changed accent
                // light. Selected: white, accent light is too weak on accent dark
                const bool changed = ParTreeView_IsChanged( par ) && !selected;

                // A long string or byte array is cut at its end (the start
                // tells more), a number at its start as before
                const Qt::TextElideMode elide = par.isNumeric() ? Qt::ElideLeft : Qt::ElideRight;

                p->setFont( rw ? GUICOMMON_TABLE_FONT_SEL : GUICOMMON_TABLE_FONT_NORMAL );
                p->setPen( changed ? GUICOMMON_TABLE_FG_CHANGED : normal );
                p->drawText( r, Qt::AlignRight | Qt::AlignVCenter,
                             QFontMetrics( p->font()).elidedText( m_view->displayText( par.getId()), elide, r.width()));
                break;
            }

            case eParTree_Unit:
            {
                p->setPen( dim );
                p->drawText( r, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText( par.getUnit(), Qt::ElideRight, r.width()));
                break;
            }

            case eParTree_Range:
            {
                // Every parameter with a real range, RW and RO: where the value
                // is and where the default is. No bar without a range, none
                // for a string or byte array (Min..Max is their length).
                if ( !par.isNumeric()) break;

                const double span = double( par.getMax()) - double( par.getMin());
                if ( !std::isfinite( span ) || ( span <= 0.0 )) break;

                const qreal val  = qBound( 0.0, ( par.getValue() - par.getMin()) / span, 1.0 );
                const qreal def  = qBound( 0.0, ( par.getDef()   - par.getMin()) / span, 1.0 );
                const QRectF bar( r.left(), r.center().y() - 1.5, r.width(), 4.0 );

                p->setPen( Qt::NoPen );
                p->setBrush( PARTREE_BAR_GROOVE );
                p->drawRoundedRect( bar, 2.0, 2.0 );

                // accent for every parameter, read-only too
                p->setBrush( GUICOMMON_BRAND_ACCENT );
                p->drawRoundedRect( QRectF( bar.left(), bar.top(), qMax( 4.0, bar.width() * val ), bar.height()), 2.0, 2.0 );

                // Default value mark
                p->fillRect( QRectF( bar.left() + bar.width() * def - 1.0, bar.top() - 3.0, 2.0, bar.height() + 6.0 ), dim );
                break;
            }

            default:
                break;
        }
    }
};

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PARTREEVIEW_API
* @{ <!-- BEGIN GROUP -->
*
*   Following functions are part of the PAR tree view API.
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ParTreeView_Slider Constructor
*
* @param[in]    parent  - Parent widget
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
ParTreeView_Slider::ParTreeView_Slider(QWidget *parent)
    : QSlider( Qt::Horizontal, parent )
{
    // A click gives focus for the keys; the wheel works on hover
    setFocusPolicy( Qt::StrongFocus );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the slider position marked as default
*
* @param[in]    pos     - Position, -1 for none
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Slider::setDefaultPosition(const int pos)
{
    m_defaultPos = pos;
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint the default mark below the slider
*
* @param[in]    event   - Paint event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Slider::paintEvent(QPaintEvent *event)
{
    // Mark first, the groove and the handle cover its middle
    if (( m_defaultPos >= minimum()) && ( m_defaultPos <= maximum()))
    {
        QStyleOptionSlider opt;
        initStyleOption( &opt );

        const QRect groove = style()->subControlRect( QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this );
        const QRect handle = style()->subControlRect( QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this );
        const int   span   = groove.width() - handle.width();
        const int   x      = groove.left() + handle.width() / 2
                           + QStyle::sliderPositionFromValue( minimum(), maximum(), m_defaultPos, span );

        QPainter p( this );
        p.fillRect( QRect( x - 1, groove.center().y() - 7, 2, 14 ), GUICOMMON_BRAND_GRAY_DIM );
    }

    QSlider::paintEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ParTreeView_Bits Constructor
*
* @param[in]    parent  - Parent widget
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
ParTreeView_Bits::ParTreeView_Bits(QWidget *parent)
    : QWidget( parent )
{
    setSizePolicy( QSizePolicy::Preferred, QSizePolicy::Fixed );
    setMinimumWidth( PARTREE_BITS_NIBBLE_W );
    setFixedHeight( PARTREE_BITS_ROW_H );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the bits to show
*
* @param[in]    bits    - Raw value (Parameter::rawBits)
* @param[in]    width   - Number of bits: 8, 16 or 32
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bits::setBits(const quint32 bits, const int width)
{
    const bool resized = ( width != m_width );

    m_bits  = bits;
    m_width = width;

    if ( resized ) setFixedHeight( heightForWidth( this->width()));
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Height for the nibble rows at the new width
*
* @param[in]    event   - Resize event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bits::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent( event );

    const int h = heightForWidth( event->size().width());
    if ( h != height()) setFixedHeight( h );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Nibbles in one row at a width: all, half, ... down to one
*
* @param[in]    w   - Widget width in px
* @return   Nibbles per row
*/
////////////////////////////////////////////////////////////////////////////////
int ParTreeView_Bits::nibblesPerRow(const int w) const
{
    int n = m_width / 4;

    while (( n > 1 ) && ( n * PARTREE_BITS_NIBBLE_W + ( n - 1 ) * PARTREE_BITS_NIBBLE_GAP > w ))
    {
        n /= 2;
    }

    return n;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Height of the nibble rows at a width
*
* @param[in]    w   - Widget width in px
* @return   Height in px
*/
////////////////////////////////////////////////////////////////////////////////
int ParTreeView_Bits::heightForWidth(int w) const
{
    const int rows = ( m_width / 4 ) / nibblesPerRow( w );

    return rows * PARTREE_BITS_ROW_H + ( rows - 1 ) * PARTREE_BITS_ROW_GAP;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Preferred size: one nibble wide, the rows wrap to any width
*
*           All nibbles in one row would make the detail card wider than
*           its scroll area.
*
* @return   Size hint
*/
////////////////////////////////////////////////////////////////////////////////
QSize ParTreeView_Bits::sizeHint(void) const
{
    return QSize( PARTREE_BITS_NIBBLE_W, height());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint the nibbles: a cell per bit (1 in accent), below it the
*           numbers of its first and last bit and its hex digit. Left-aligned
*           under the value, most significant nibble first.
*
* @param[in]    event   - Paint event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bits::paintEvent(QPaintEvent *event)
{
    Q_UNUSED( event );

    QPainter p( this );
    p.setRenderHint( QPainter::Antialiasing );

    QFont cellFont( GUICOMMON_FONT_FAMILY, 10, QFont::Bold );
    QFont bitFont(  GUICOMMON_FONT_FAMILY, 8 );
    QFont hexFont(  GUICOMMON_FONT_FAMILY, 10, QFont::Bold );

    const int nibbles = m_width / 4;
    const int perRow  = nibblesPerRow( width());

    for ( int k = 0; k < nibbles; k++ )
    {
        // Nibble k from the most significant one
        const int   row  = k / perRow;
        const int   col  = k % perRow;
        const int   x0   = col * ( PARTREE_BITS_NIBBLE_W + PARTREE_BITS_NIBBLE_GAP );
        const int   y0   = row * ( PARTREE_BITS_ROW_H + PARTREE_BITS_ROW_GAP );
        const int   high = m_width - 1 - 4 * k;

        p.setFont( cellFont );
        for ( int i = 0; i < 4; i++ )
        {
            const bool  one  = ( m_bits >> ( high - i )) & 1u;
            const QRect cell( x0 + i * ( PARTREE_BITS_CELL_W + PARTREE_BITS_CELL_GAP ), y0,
                              PARTREE_BITS_CELL_W, PARTREE_BITS_CELL_H );

            p.setPen( Qt::NoPen );
            p.setBrush( one ? GUICOMMON_BRAND_ACCENT : PARTREE_BITS_ZERO_BG );
            p.drawRoundedRect( cell, 3, 3 );
            p.setPen( one ? GUICOMMON_TABLE_FG_SEL : GUICOMMON_BRAND_GRAY_DIM );
            p.drawText( cell, Qt::AlignCenter, one ? "1" : "0" );
        }

        // Bit numbers at the ends, hex digit in the middle
        const QRect label( x0, y0 + PARTREE_BITS_CELL_H + 2, PARTREE_BITS_NIBBLE_W, PARTREE_BITS_ROW_H - PARTREE_BITS_CELL_H - 2 );

        p.setFont( bitFont );
        p.setPen( GUICOMMON_BRAND_GRAY_DIM );
        p.drawText( label, Qt::AlignLeft  | Qt::AlignVCenter, QString::number( high ));
        p.drawText( label, Qt::AlignRight | Qt::AlignVCenter, QString::number( high - 3 ));

        p.setFont( hexFont );
        p.setPen( GUICOMMON_TABLE_FG_NORMAL );
        p.drawText( label, Qt::AlignCenter, QString::number(( m_bits >> ( high - 3 )) & 0xFu, 16 ).toUpper());
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ParTreeView_Bytes Constructor
*
* @param[in]    parent  - Parent widget
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
ParTreeView_Bytes::ParTreeView_Bytes(QWidget *parent)
    : QWidget( parent )
    , m_text( GUICOMMON_TEXT_NORMAL )
{
    setSizePolicy( QSizePolicy::Preferred, QSizePolicy::Fixed );
    setMinimumWidth( PARTREE_BYTES_TILE_W );
    setFixedHeight( PARTREE_BYTES_ROW_H );

    // Pointing hand over the bits and bytes that can be changed
    setMouseTracking( true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bits and bytes can be changed (RW parameter, port open)
*
* @param[in]    editable    - true to allow changes
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::setEditable(const bool editable)
{
    m_editable = editable;

    if ( !editable )
    {
        closeEditor();
        unsetCursor();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Tile of a byte in the Bytes view
*
* @param[in]    i   - Byte index
* @return   Tile rectangle (without the index below it)
*/
////////////////////////////////////////////////////////////////////////////////
QRect ParTreeView_Bytes::tileRect(const int i) const
{
    const int perRow = wordsPerRow( width());
    const int word   = i / 4;
    const int x      = ( word % perRow ) * ( PARTREE_BYTES_WORD_W + PARTREE_BYTES_WORD_GAP )
                     + ( i % 4 ) * ( PARTREE_BYTES_TILE_W + PARTREE_BYTES_TILE_GAP );
    const int y      = ( word / perRow ) * ( PARTREE_BYTES_ROW_H + PARTREE_BYTES_ROW_GAP );

    return QRect( x, y, PARTREE_BYTES_TILE_W, PARTREE_BITS_CELL_H );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bit cell under a point in the Bits view
*
* @param[in]    pos     - Point in widget coordinates
* @param[out]   byte    - Byte index
* @param[out]   bit     - Cell from the left, 0 (bit 7) .. 7 (bit 0)
* @return   true if the point is on a bit cell
*/
////////////////////////////////////////////////////////////////////////////////
bool ParTreeView_Bytes::bitAt(const QPoint &pos, int *byte, int *bit) const
{
    if ( !m_bitRows || ( pos.y() < 0 )) return false;

    const int row = pos.y() / PARTREE_BYTES_BITROW_H;
    if (( row >= m_bytes.size()) || ( pos.y() % PARTREE_BYTES_BITROW_H >= PARTREE_BITS_CELL_H )) return false;

    int       x      = pos.x() - PARTREE_BYTES_CELLS_X;
    const int nibble = ( x >= PARTREE_BITS_NIBBLE_W + PARTREE_BITS_NIBBLE_GAP ) ? 1 : 0;
    x -= nibble * ( PARTREE_BITS_NIBBLE_W + PARTREE_BITS_NIBBLE_GAP );

    if (( x < 0 ) || ( x >= PARTREE_BITS_NIBBLE_W )) return false;
    if ( x % ( PARTREE_BITS_CELL_W + PARTREE_BITS_CELL_GAP ) >= PARTREE_BITS_CELL_W ) return false;

    *byte = row;
    *bit  = nibble * 4 + x / ( PARTREE_BITS_CELL_W + PARTREE_BITS_CELL_GAP );
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set one byte: shown at once, the whole array goes to onEdit
*
* @param[in]    i       - Byte index
* @param[in]    value   - New value
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::changeByte(const int i, const quint8 value)
{
    if (( i < 0 ) || ( i >= m_bytes.size())) return;
    if ( static_cast<quint8>( m_bytes.at( i )) == value ) return;

    m_bytes[i] = static_cast<char>( value );
    update();

    if ( onEdit ) onEdit( m_bytes );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Open the field over a byte tile (Bytes view)
*
* @param[in]    i   - Byte index
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::editByte(const int i)
{
    if ( nullptr == m_editor )
    {
        m_editor = new QLineEdit( this );
        m_editor->setFrame( false );
        m_editor->setAlignment( Qt::AlignCenter );
        m_editor->setMaxLength( 2 );
        m_editor->setFont( QFont( GUICOMMON_FONT_FAMILY, 10, QFont::Bold ));
        m_editor->setValidator( new QRegularExpressionValidator( QRegularExpression( "[0-9A-Fa-f]{1,2}" ), m_editor ));
        // Once, at creation: the card's field rules would make it larger than the tile
        m_editor->setStyleSheet( QString( "QLineEdit { padding: 0px; margin: 0px; min-height: 0px; border-radius: 3px;"
                                          " border: 1px solid %1; background: #1e1e1e; color: %2; }" )
                                     .arg( GUICOMMON_BRAND_ACCENT.name(), GUICOMMON_TEXT_NORMAL ));
        m_editor->setToolTip( "Hex value of the byte, Enter writes it, Esc cancels" );
        m_editor->installEventFilter( this );

        connect( m_editor, &QLineEdit::returnPressed, this, [this]() { commitEdit(); });
    }

    m_editIndex = i;
    m_editor->setGeometry( tileRect( i ));
    m_editor->setText( QString( "%1" ).arg( static_cast<quint8>( m_bytes.at( i )), 2, 16, QChar( '0' )).toUpper());
    m_editor->show();
    m_editor->setFocus();
    m_editor->selectAll();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Take the value of the byte field and close it
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::commitEdit(void)
{
    if (( nullptr == m_editor ) || ( m_editIndex < 0 )) return;

    const int  i  = m_editIndex;
    bool       ok = false;
    const uint v  = m_editor->text().toUInt( &ok, 16 );

    closeEditor();
    if ( ok && ( v <= 0xFFu )) changeByte( i, static_cast<quint8>( v ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Close the byte field without a change
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::closeEditor(void)
{
    m_editIndex = -1;
    if (( nullptr != m_editor ) && m_editor->isVisible()) m_editor->hide();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Byte field: Esc and losing the focus close it without a change
*
* @param[in]    watched - Byte field
* @param[in]    event   - Event
* @return   true if the event was used here
*/
////////////////////////////////////////////////////////////////////////////////
bool ParTreeView_Bytes::eventFilter(QObject *watched, QEvent *event)
{
    if (( watched == m_editor ) && ( m_editIndex >= 0 ))
    {
        if (( QEvent::KeyPress == event->type()) && ( Qt::Key_Escape == static_cast<QKeyEvent *>( event )->key()))
        {
            closeEditor();
            return true;
        }

        if ( QEvent::FocusOut == event->type())
        {
            closeEditor();
        }
    }

    return QWidget::eventFilter( watched, event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Click on a bit cell (Bits view): the bit toggles
*
* @param[in]    event   - Mouse event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::mousePressEvent(QMouseEvent *event)
{
    int byte = -1;
    int bit  = -1;

    if ( m_editable && ( Qt::LeftButton == event->button()) && bitAt( event->pos(), &byte, &bit ))
    {
        changeByte( byte, static_cast<quint8>( m_bytes.at( byte )) ^ static_cast<quint8>( 0x80u >> bit ));
        event->accept();
        return;
    }

    QWidget::mousePressEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Double click: on a byte tile (Bytes view) opens its field; on a
*           bit cell (Bits view) it is the second click, the bit toggles again
*
* @param[in]    event   - Mouse event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::mouseDoubleClickEvent(QMouseEvent *event)
{
    if ( m_editable && ( Qt::LeftButton == event->button()))
    {
        if ( m_bitRows )
        {
            mousePressEvent( event );
            return;
        }

        const int i = byteAt( event->pos());
        if (( i >= 0 ) && tileRect( i ).contains( event->pos()))
        {
            editByte( i );
            event->accept();
            return;
        }
    }

    QWidget::mouseDoubleClickEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Pointing hand over a bit cell or byte tile that can be changed
*
* @param[in]    event   - Mouse event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::mouseMoveEvent(QMouseEvent *event)
{
    bool hand = false;

    if ( m_editable )
    {
        int byte = -1;
        int bit  = -1;

        if ( m_bitRows )
        {
            hand = bitAt( event->pos(), &byte, &bit );
        }
        else
        {
            const int i = byteAt( event->pos());
            hand = ( i >= 0 ) && tileRect( i ).contains( event->pos());
        }
    }

    if ( hand ) setCursor( Qt::PointingHandCursor );
    else        unsetCursor();

    QWidget::mouseMoveEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the bytes and the view
*
* @param[in]    bytes   - Value of the byte array
* @param[in]    bitRows - true: a row of bits per byte, false: hex tiles
* @param[in]    text    - Colour of the hex digits (changed values in accent)
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::setBytes(const QByteArray &bytes, const bool bitRows, const QColor &text)
{
    // An open byte field stays over the same bytes only (another parameter,
    // view or device value closes it)
    if (( bitRows != m_bitRows ) || ( bytes != m_bytes )) closeEditor();

    m_bytes   = bytes;
    m_bitRows = bitRows;
    m_text    = text;

    const int h = heightForWidth( width());
    if ( h != height()) setFixedHeight( h );
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Height for the rows at the new width
*
* @param[in]    event   - Resize event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent( event );

    const int h = heightForWidth( event->size().width());
    if ( h != height()) setFixedHeight( h );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Words of 4 bytes in one row of the Bytes view at a width
*
* @param[in]    w   - Widget width in px
* @return   Words per row, at least 1
*/
////////////////////////////////////////////////////////////////////////////////
int ParTreeView_Bytes::wordsPerRow(const int w) const
{
    return qMax( 1, ( w + PARTREE_BYTES_WORD_GAP ) / ( PARTREE_BYTES_WORD_W + PARTREE_BYTES_WORD_GAP ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Height of the rows at a width
*
* @param[in]    w   - Widget width in px
* @return   Height in px
*/
////////////////////////////////////////////////////////////////////////////////
int ParTreeView_Bytes::heightForWidth(int w) const
{
    const int n = m_bytes.size();

    if ( n <= 0 ) return 0;
    if ( m_bitRows ) return n * PARTREE_BYTES_BITROW_H - ( PARTREE_BYTES_BITROW_H - PARTREE_BITS_CELL_H );

    const int words = ( n + 3 ) / 4;
    const int rows  = ( words + wordsPerRow( w ) - 1 ) / wordsPerRow( w );

    return rows * PARTREE_BYTES_ROW_H + ( rows - 1 ) * PARTREE_BYTES_ROW_GAP;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Preferred size: one word wide, the rows wrap to any width
*
* @return   Size hint
*/
////////////////////////////////////////////////////////////////////////////////
QSize ParTreeView_Bytes::sizeHint(void) const
{
    return QSize( PARTREE_BYTES_WORD_W, height());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Byte under a point
*
* @param[in]    pos     - Point in widget coordinates
* @return   Byte index, -1 if none
*/
////////////////////////////////////////////////////////////////////////////////
int ParTreeView_Bytes::byteAt(const QPoint &pos) const
{
    if (( pos.x() < 0 ) || ( pos.y() < 0 )) return -1;

    int i = -1;

    if ( m_bitRows )
    {
        i = pos.y() / PARTREE_BYTES_BITROW_H;
    }
    else
    {
        // The tile and the index below it
        for ( int k = 0; k < m_bytes.size(); k++ )
        {
            if ( tileRect( k ).adjusted( 0, 0, 0, PARTREE_BYTES_ROW_H - PARTREE_BITS_CELL_H ).contains( pos )) return k;
        }
        return -1;
    }

    return ( i < m_bytes.size()) ? i : -1;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Tooltip of the byte under the mouse: index, bit range and value
*
* @param[in]    event   - Event
* @return   true if handled
*/
////////////////////////////////////////////////////////////////////////////////
bool ParTreeView_Bytes::event(QEvent *event)
{
    if ( QEvent::ToolTip == event->type())
    {
        QHelpEvent * help = static_cast<QHelpEvent *>( event );
        const int    i    = byteAt( help->pos());

        if ( i < 0 )
        {
            QToolTip::hideText();
            event->ignore();
            return true;
        }

        const uint    v   = static_cast<quint8>( m_bytes.at( i ));
        const QString hex = QString( "%1" ).arg( v, 2, 16, QChar( '0' )).toUpper();
        QString       tip = QString( "Byte %1, bit %2..%3: 0x%4 = %5" ).arg( i ).arg( i * 8 + 7 ).arg( i * 8 ).arg( hex ).arg( v );

        if ( m_editable ) tip += m_bitRows ? "\nClick a bit to change it and write the value" : "\nDouble-click to change the byte and write the value";
        QToolTip::showText( help->globalPos(), tip, this );
        return true;
    }

    return QWidget::event( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint the bytes: hex tiles in words with their index below, or a
*           row per byte with its index, hex, bits (1 in accent, most
*           significant first) and bit range
*
* @param[in]    event   - Paint event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView_Bytes::paintEvent(QPaintEvent *event)
{
    QPainter p( this );
    p.setRenderHint( QPainter::Antialiasing );

    QFont hexFont(   GUICOMMON_FONT_FAMILY, 10, QFont::Bold );
    QFont labelFont( GUICOMMON_FONT_FAMILY, 8 );

    const int n = m_bytes.size();

    if ( !m_bitRows )
    {
        const int perRow = wordsPerRow( width());

        for ( int i = 0; i < n; i++ )
        {
            const int   word = i / 4;
            const int   x    = ( word % perRow ) * ( PARTREE_BYTES_WORD_W + PARTREE_BYTES_WORD_GAP )
                             + ( i % 4 ) * ( PARTREE_BYTES_TILE_W + PARTREE_BYTES_TILE_GAP );
            const int   y    = ( word / perRow ) * ( PARTREE_BYTES_ROW_H + PARTREE_BYTES_ROW_GAP );
            const QRect tile( x, y, PARTREE_BYTES_TILE_W, PARTREE_BITS_CELL_H );

            if ( !event->rect().intersects( QRect( x, y, PARTREE_BYTES_TILE_W, PARTREE_BYTES_ROW_H ))) continue;

            const quint8 v = static_cast<quint8>( m_bytes.at( i ));

            p.setPen( Qt::NoPen );
            p.setBrush( PARTREE_BITS_ZERO_BG );
            p.drawRoundedRect( tile, 3, 3 );

            p.setFont( hexFont );
            p.setPen(( 0 == v ) ? GUICOMMON_BRAND_GRAY_DIM : m_text );
            p.drawText( tile, Qt::AlignCenter, QString( "%1" ).arg( v, 2, 16, QChar( '0' )).toUpper());

            p.setFont( labelFont );
            p.setPen( GUICOMMON_BRAND_GRAY_DIM );
            p.drawText( QRect( x, y + PARTREE_BITS_CELL_H + 2, PARTREE_BYTES_TILE_W, PARTREE_BYTES_ROW_H - PARTREE_BITS_CELL_H - 2 ),
                        Qt::AlignCenter, QString::number( i ));
        }
        return;
    }

    for ( int i = 0; i < n; i++ )
    {
        const int y = i * PARTREE_BYTES_BITROW_H;

        if ( !event->rect().intersects( QRect( 0, y, width(), PARTREE_BITS_CELL_H ))) continue;

        const quint8 v = static_cast<quint8>( m_bytes.at( i ));

        p.setFont( labelFont );
        p.setPen( GUICOMMON_BRAND_GRAY_DIM );
        p.drawText( QRect( 0, y, PARTREE_BYTES_INDEX_W, PARTREE_BITS_CELL_H ), Qt::AlignRight | Qt::AlignVCenter, QString::number( i ));

        p.setFont( hexFont );
        p.setPen(( 0 == v ) ? GUICOMMON_BRAND_GRAY_DIM : m_text );
        p.drawText( QRect( PARTREE_BYTES_HEX_X, y, PARTREE_BYTES_CELLS_X - PARTREE_BYTES_HEX_X, PARTREE_BITS_CELL_H ),
                    Qt::AlignLeft | Qt::AlignVCenter, QString( "%1" ).arg( v, 2, 16, QChar( '0' )).toUpper());

        for ( int k = 0; k < 8; k++ )
        {
            const bool  one  = ( v >> ( 7 - k )) & 1u;
            const int   x    = PARTREE_BYTES_CELLS_X + (( k < 4 ) ? 0 : PARTREE_BITS_NIBBLE_W + PARTREE_BITS_NIBBLE_GAP )
                             + ( k % 4 ) * ( PARTREE_BITS_CELL_W + PARTREE_BITS_CELL_GAP );
            const QRect cell( x, y, PARTREE_BITS_CELL_W, PARTREE_BITS_CELL_H );

            p.setPen( Qt::NoPen );
            p.setBrush( one ? GUICOMMON_BRAND_ACCENT : PARTREE_BITS_ZERO_BG );
            p.drawRoundedRect( cell, 3, 3 );
            p.setPen( one ? GUICOMMON_TABLE_FG_SEL : GUICOMMON_BRAND_GRAY_DIM );
            p.drawText( cell, Qt::AlignCenter, one ? "1" : "0" );
        }

        // Bit range, only where it fits
        if ( width() > PARTREE_BYTES_RANGE_X + 40 )
        {
            p.setFont( labelFont );
            p.setPen( GUICOMMON_BRAND_GRAY_DIM );
            p.drawText( QRect( PARTREE_BYTES_RANGE_X, y, width() - PARTREE_BYTES_RANGE_X, PARTREE_BITS_CELL_H ),
                        Qt::AlignLeft | Qt::AlignVCenter, QString( "bit %1..%2" ).arg( i * 8 + 7 ).arg( i * 8 ));
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ParTreeView Constructor
*
* @param[in]    parent  - Parent widget
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
ParTreeView::ParTreeView(QWidget *parent)
    : QWidget( parent )
{
    QVBoxLayout * layout = new QVBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );

    // Tree card and detail card side by side, split in the middle; the gap
    // between them is the splitter handle, as wide as the page spacing
    m_splitter = new QSplitter( Qt::Horizontal, this );
    m_splitter->setObjectName( "parTreeSplitter" );
    m_splitter->setChildrenCollapsible( false );
    m_splitter->setHandleWidth( 16 );
    layout->addWidget( m_splitter );

    QGroupBox * treeCard = new QGroupBox( m_splitter );
    treeCard->setProperty( "card", true );
    QVBoxLayout * treeLayout = new QVBoxLayout( treeCard );

    // Tree
    m_tree = new QTreeWidget( treeCard );
    treeLayout->addWidget( m_tree );
    m_tree->setObjectName( "parTree" );
    m_tree->setColumnCount( eParTreeNumOf );
    m_tree->setHeaderLabels({ " Parameter", " Value", " Unit", " Range", "" });
    m_tree->setRootIsDecorated( false );
    m_tree->setIndentation( 0 );
    m_tree->setUniformRowHeights( false );
    // No focus frame around the selected row (the table has none either)
    m_tree->setAllColumnsShowFocus( false );
    m_tree->setSelectionMode( QAbstractItemView::SingleSelection );
    m_tree->setExpandsOnDoubleClick( false );
    m_tree->setAnimated( true );
    m_tree->setMinimumWidth( 500 );
    m_tree->setItemDelegate( new ParTreeView_Delegate( this ));
    m_tree->setContextMenuPolicy( Qt::CustomContextMenu );

    QHeaderView * header = m_tree->header();
    header->setStretchLastSection( false );
    header->setDefaultAlignment( Qt::AlignLeft | Qt::AlignVCenter );
    header->setSectionResizeMode( eParTree_Name,  QHeaderView::Stretch );
    header->setSectionResizeMode( eParTree_Value, QHeaderView::Interactive );
    header->setSectionResizeMode( eParTree_Unit,  QHeaderView::Interactive );
    header->setSectionResizeMode( eParTree_Range,   QHeaderView::Interactive );
    header->setSectionResizeMode( eParTree_Buttons, QHeaderView::Fixed );
    m_tree->setColumnWidth( eParTree_Buttons, 70 );
    // Value, unit and range widths of the last session (a list of two from
    // before the range column also loads); the unit fits 6 characters
    const QVariantList widths = AppSettings::value( AppSettingsKey::ParTreeColumns ).toList();
    const bool         saved  = ( widths.size() >= 2 );
    m_tree->setColumnWidth( eParTree_Value, saved ? widths[0].toInt() : PARTREE_VALUE_W );
    m_tree->setColumnWidth( eParTree_Unit,  qMax( saved ? widths[1].toInt() : 0, unitColumnMinWidth()));
    m_tree->setColumnWidth( eParTree_Range, ( widths.size() >= 3 ) ? widths[2].toInt() : PARTREE_RANGE_W );
    m_rangeWidth = qMax( m_tree->columnWidth( eParTree_Range ), header->minimumSectionSize());
    m_valueWidth = m_tree->columnWidth( eParTree_Value );
    m_tree->headerItem()->setTextAlignment( eParTree_Value, Qt::AlignRight | Qt::AlignVCenter );

    // Collapse all: small button at the right end of the column titles (as in the table)
    m_collapseAllBtn = new QPushButton( header );
    m_collapseAllBtn->setIconSize( QSize( 18, 18 ));
    m_collapseAllBtn->setFixedSize( 28, 28 );
    m_collapseAllBtn->setToolTip( "Collapse all groups" );
    m_collapseAllBtn->setProperty( "tableAction", true );
    connect( m_collapseAllBtn, &QPushButton::clicked, this, &ParTreeView::collapseAllRequested );

    // Expand all: left of collapse all
    m_expandAllBtn = new QPushButton( header );
    m_expandAllBtn->setIconSize( QSize( 18, 18 ));
    m_expandAllBtn->setFixedSize( 28, 28 );
    m_expandAllBtn->setToolTip( "Expand all groups" );
    m_expandAllBtn->setProperty( "tableAction", true );
    connect( m_expandAllBtn, &QPushButton::clicked, this, &ParTreeView::expandAllRequested );

    // The name column stretches, so it resizes with the header
    connect( header, &QHeaderView::sectionResized, this, [this, header](int logicalIndex)
    {
        if ( eParTree_Name != logicalIndex ) return;

        // Room for the names changed: refit a HEX/BIN text, queued (a
        // width set while the header lays out its stretch is overwritten)
        if ( !m_fittingValue ) QMetaObject::invokeMethod( this, &ParTreeView::fitValueColumn, Qt::QueuedConnection );

        m_collapseAllBtn->move( header->width() - m_collapseAllBtn->width() - 6,
                                ( header->height() - m_collapseAllBtn->height()) / 2 );
        m_expandAllBtn->move( m_collapseAllBtn->x() - m_expandAllBtn->width() - 2, m_collapseAllBtn->y());
    });

    // The user's value width; widening for a HEX/BIN text is not it
    connect( header, &QHeaderView::sectionResized, this, [this](int logicalIndex, int, int newSize)
    {
        if (( eParTree_Value == logicalIndex ) && !m_fittingValue ) m_valueWidth = newSize;

        // 0 while hidden
        if (( eParTree_Range == logicalIndex ) && ( newSize > 0 )) m_rangeWidth = newSize;
    });

    // Fold arrows: hover and clicks on the viewport
    m_tree->setMouseTracking( true );
    m_tree->viewport()->installEventFilter( this );

    connect( m_tree, &QTreeWidget::itemClicked,       this, &ParTreeView::itemClicked );
    connect( m_tree, &QTreeWidget::itemDoubleClicked, this, &ParTreeView::itemDoubleClicked );

    connect( m_tree, &QTreeWidget::itemSelectionChanged, this, [this]()
    {
        const QList<QTreeWidgetItem *> items = m_tree->selectedItems();
        const QString id = items.isEmpty() ? QString() : items.first()->data( eParTree_Name, PARTREE_ID_ROLE ).toString();

        if ( id == m_selectedId ) return;

        // A slider key press not yet written belongs to the previous parameter
        if ( m_sliderTimer->isActive())
        {
            m_sliderTimer->stop();
            writeSlider();
        }

        // A typed value belongs to the previous parameter
        m_edit->clear();
        m_editError->hide();

        m_selectedId = id;
        showDetail();
        emit selected( m_selectedId );
    });

    connect( m_tree, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &pos)
    {
        QTreeWidgetItem * item = m_tree->itemAt( pos );
        if (( nullptr == item ) || !m_portOpen ) return;

        const QString id = item->data( eParTree_Name, PARTREE_ID_ROLE ).toString();
        if ( id.isEmpty()) return;

        m_tree->setCurrentItem( item );
        emit contextMenuRequested( id, m_tree->viewport()->mapToGlobal( pos ));
    });

    // Copy takes the shown value only
    QShortcut * copyShortcut = new QShortcut( QKeySequence::Copy, m_tree );
    copyShortcut->setContext( Qt::WidgetShortcut );
    connect( copyShortcut, &QShortcut::activated, this, [this]()
    {
        if ( !m_selectedId.isEmpty())
        {
            QGuiApplication::clipboard()->setText( displayText( m_selectedId ));
        }
    });

    // Right column: the PAR toolbar card (setToolbar) above the detail card,
    // so the tree card gets the full page height
    QWidget     * rightColumn = new QWidget( m_splitter );
    QVBoxLayout * rightLayout = new QVBoxLayout( rightColumn );
    rightLayout->setContentsMargins( 0, 0, 0, 0 );
    rightLayout->setSpacing( 16 );

    m_toolbarCard = new QGroupBox( rightColumn );
    m_toolbarCard->setProperty( "card", true );
    m_toolbarLayout = new QVBoxLayout( m_toolbarCard );
    m_toolbarCard->hide();
    rightLayout->addWidget( m_toolbarCard );

    QGroupBox * detailCard = new QGroupBox( rightColumn );
    detailCard->setProperty( "card", true );
    QVBoxLayout * detailLayout = new QVBoxLayout( detailCard );
    detailLayout->addWidget( buildDetailPanel());
    rightLayout->addWidget( detailCard, 1 );

    // Button feedback ends after this time, as the Read All flash
    m_btnTimer = new QTimer( this );
    m_btnTimer->setSingleShot( true );
    m_btnTimer->setInterval( PARTREE_BUTTON_FLASH_MS );
    connect( m_btnTimer, &QTimer::timeout, this, [this]()
    {
        resetPushButtonBgColor( m_flashedBtn );
        m_flashedBtn = nullptr;
    });

    // Both halves grow alike, the split starts in the middle
    m_splitter->setStretchFactor( 0, 1 );
    m_splitter->setStretchFactor( 1, 1 );
    m_splitter->setSizes({ 10000, 10000 });

    // Split of the last session, saved when the user moves it
    const QByteArray state = AppSettings::value( AppSettingsKey::ParTreeSplit ).toByteArray();
    if ( !state.isEmpty()) m_splitter->restoreState( state );

    connect( m_splitter, &QSplitter::splitterMoved, this, [this]()
    {
        AppSettings::setValue( AppSettingsKey::ParTreeSplit, m_splitter->saveState());
    });

    showDetail();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Build the detail panel of the right card
*
* @return   Scroll area holding the panel
*/
////////////////////////////////////////////////////////////////////////////////
QWidget *ParTreeView::buildDetailPanel(void)
{
    QScrollArea * scroll = new QScrollArea();
    scroll->setObjectName( "parDetailScroll" );
    scroll->setWidgetResizable( true );
    scroll->setFrameShape( QFrame::NoFrame );
    scroll->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    scroll->setMinimumWidth( 300 );

    QWidget * content = new QWidget();
    content->setObjectName( "parDetailContent" );
    scroll->setWidget( content );

    QVBoxLayout * outer = new QVBoxLayout( content );
    outer->setContentsMargins( 8, 4, 8, 8 );
    outer->setAlignment( Qt::AlignTop );

    m_hint = new QLabel( "Select a parameter", content );
    m_hint->setProperty( "ctrlDim", true );
    outer->addWidget( m_hint );

    m_detail = new QWidget( content );
    outer->addWidget( m_detail );

    QVBoxLayout * v = new QVBoxLayout( m_detail );
    v->setContentsMargins( 0, 0, 0, 0 );
    v->setSpacing( 8 );

    auto separator = [this]()
    {
        QFrame * line = new QFrame( m_detail );
        line->setProperty( "separator", true );
        line->setFixedHeight( 1 );
        return line;
    };

    auto secondary = [this](const QString &text)
    {
        QPushButton * btn = new QPushButton( text, m_detail );
        btn->setProperty( "secondary", true );
        return btn;
    };

    // Groupe and ID, name
    m_path = new QLabel( m_detail );
    m_path->setProperty( "ctrlDim", true );
    m_path->setTextInteractionFlags( Qt::TextSelectableByMouse );
    v->addWidget( m_path );

    m_name = new QLabel( m_detail );
    m_name->setProperty( "cardTitle", true );
    m_name->setWordWrap( true );
    m_name->setIndent( 0 );
    m_name->setTextInteractionFlags( Qt::TextSelectableByMouse );
    v->addWidget( m_name );

    // Value, unit and default
    // A byte array: its length and the Bytes/Bits switch, then the bytes
    // (Bytes: hex tiles, Bits: a row of bits per byte), the view kept per
    // parameter for the session
    m_byteBar = new QWidget( m_detail );
    QHBoxLayout * byteLayout = new QHBoxLayout( m_byteBar );
    byteLayout->setContentsMargins( 0, 0, 0, 0 );
    byteLayout->setSpacing( 0 );
    m_byteCount = new QLabel( m_byteBar );
    m_byteCount->setProperty( "ctrlDim", true );
    m_bytesBtn = new QPushButton( "Bytes", m_byteBar );
    m_bitsBtn  = new QPushButton( "Bits",  m_byteBar );
    m_bytesBtn->setToolTip( "A hex tile per byte, 4 bytes (a 32-bit word) side by side" );
    m_bitsBtn->setToolTip( "A row of bits per byte, as in Display as BIN" );
    for ( QPushButton * btn : { m_bytesBtn, m_bitsBtn })
    {
        btn->setCheckable( true );
        btn->setAutoExclusive( true );
        btn->setFocusPolicy( Qt::NoFocus );
    }
    m_bytesBtn->setProperty( "segment", "first" );
    m_bitsBtn->setProperty( "segment", "last" );
    byteLayout->addWidget( m_byteCount );
    byteLayout->addStretch( 1 );
    byteLayout->addWidget( m_bytesBtn );
    byteLayout->addWidget( m_bitsBtn );
    m_byteBar->hide();
    v->addWidget( m_byteBar );

    m_byteView = new ParTreeView_Bytes( m_detail );
    m_byteView->hide();
    v->addWidget( m_byteView );

    // A bit or byte changed there: the whole array is written, the row
    // flashes with the response (no button, as for the switch)
    m_byteView->onEdit = [this](const QByteArray &bytes)
    {
        const Parameter * par = parameter( m_selectedId );
        if (( nullptr == par ) || !m_portOpen || !par->getAccess()) return;

        const QString cli = Parameter::bytesToHex( bytes, false );
        QString       error;

        if ( !par->checkCliValue( cli, &error ))
        {
            m_editError->setText( error );
            m_editError->show();
            return;
        }

        m_editError->hide();
        m_pendingBtn = nullptr;
        emit writeRequested( m_selectedId, cli );
    };

    for ( QPushButton * btn : { m_bytesBtn, m_bitsBtn })
    {
        connect( btn, &QPushButton::clicked, this, [this]()
        {
            const Parameter * par = parameter( m_selectedId );
            if ( nullptr == par ) return;

            if ( m_bitsBtn->isChecked()) m_byteBits.insert( m_selectedId );
            else                         m_byteBits.remove( m_selectedId );

            showDetailValue( *par, ParTreeView_IsChanged( *par ));
        });
    }

    // A string value (or a byte array that is empty or not hex) in its own
    // label above the row (full width, wraps, keeps spaces); the row then
    // holds only the default
    m_valueLong = new ParTreeView_WrapLabel( m_detail );
    m_valueLong->setProperty( "parValue", true );
    m_valueLong->setTextFormat( Qt::RichText );
    m_valueLong->setWordWrap( true );
    m_valueLong->setTextInteractionFlags( Qt::TextSelectableByMouse );
    m_valueLong->hide();
    v->addWidget( m_valueLong );

    QHBoxLayout * valueRow = new QHBoxLayout();
    valueRow->setSpacing( 6 );
    m_value = new QLabel( m_detail );
    m_value->setProperty( "parValue", true );
    m_value->setTextFormat( Qt::RichText );
    m_value->setTextInteractionFlags( Qt::TextSelectableByMouse );
    m_unit = new QLabel( m_detail );
    m_default = new QLabel( m_detail );
    m_default->setProperty( "ctrlDim", true );
    valueRow->addWidget( m_value, 0, Qt::AlignBaseline );
    valueRow->addWidget( m_unit, 0, Qt::AlignBaseline );
    valueRow->addStretch( 1 );
    valueRow->addWidget( m_default, 0, Qt::AlignBaseline );
    v->addLayout( valueRow );

    // Display as BIN: the bits in nibbles
    m_bits = new ParTreeView_Bits( m_detail );
    m_bits->setToolTip( "Bits of the value, most significant first" );
    v->addWidget( m_bits );

    // Range parameters (0..1 too): slider, writes on release
    m_sliderBox = new QWidget( m_detail );
    QVBoxLayout * sliderLayout = new QVBoxLayout( m_sliderBox );
    sliderLayout->setContentsMargins( 0, 4, 0, 0 );
    sliderLayout->setSpacing( 2 );
    m_slider = new ParTreeView_Slider( m_sliderBox );
    m_slider->setObjectName( "parDetailSlider" );
    m_slider->setToolTip( "Release to write the value to the device" );
    sliderLayout->addWidget( m_slider );

    QHBoxLayout * limits = new QHBoxLayout();
    m_sliderMin = new QLabel( m_sliderBox );
    m_sliderMax = new QLabel( m_sliderBox );
    m_sliderMin->setProperty( "ctrlDim", true );
    m_sliderMax->setProperty( "ctrlDim", true );
    limits->addWidget( m_sliderMin );
    limits->addStretch( 1 );
    limits->addWidget( m_sliderMax );
    sliderLayout->addLayout( limits );
    v->addWidget( m_sliderBox );

    m_sliderTimer = new QTimer( this );
    m_sliderTimer->setSingleShot( true );
    m_sliderTimer->setInterval( PARTREE_SLIDER_WRITE_MS );
    connect( m_sliderTimer, &QTimer::timeout,           this, &ParTreeView::writeSlider );
    connect( m_slider,      &QSlider::valueChanged,     this, &ParTreeView::sliderMoved );
    connect( m_slider,      &QSlider::sliderReleased,   this, [this]()
    {
        m_sliderTimer->stop();
        writeSlider();
    });

    // Device operations together: typed value with Write and Set to default,
    // Read below Write. RO parameters keep only Read.
    m_editRow = new QWidget( m_detail );
    QGridLayout * editLayout = new QGridLayout( m_editRow );
    editLayout->setContentsMargins( 0, 4, 0, 0 );
    editLayout->setHorizontalSpacing( 8 );
    editLayout->setVerticalSpacing( 8 );
    m_edit = new QLineEdit( m_editRow );
    m_edit->setPlaceholderText( "New value" );
    m_edit->setAlignment( Qt::AlignRight | Qt::AlignVCenter );
    m_edit->setMinimumWidth( 120 );

    // Numbers only, pattern per parameter (Parameter::inputPattern)
    m_validator = new QRegularExpressionValidator( m_edit );
    m_edit->setValidator( m_validator );

    m_editUnit = new QLabel( m_editRow );
    m_writeBtn = secondary( "Write" );
    m_writeBtn->setParent( m_editRow );
    m_writeBtn->setToolTip( "Write the typed value to the device (Enter)" );
    m_defaultBtn = secondary( "Set to default" );
    m_defaultBtn->setParent( m_editRow );
    m_readBtn = secondary( "Read" );
    m_readBtn->setParent( m_editRow );
    m_readBtn->setToolTip( "Read the value from the device" );
    editLayout->addWidget( m_edit,       0, 0 );
    editLayout->addWidget( m_editUnit,   0, 1 );
    editLayout->addWidget( m_writeBtn,   0, 2 );
    editLayout->addWidget( m_defaultBtn, 0, 3 );
    editLayout->addWidget( m_readBtn,    1, 2 );
    editLayout->setColumnStretch( 0, 1 );
    v->addWidget( m_editRow );

    // Why a typed string or byte array is refused, until the text changes
    m_editError = new QLabel( m_detail );
    m_editError->setWordWrap( true );
    m_editError->setStyleSheet( QString( "color: %1;" ).arg( GUICOMMON_TEXT_ERROR ));
    m_editError->hide();
    v->addWidget( m_editError );
    connect( m_edit, &QLineEdit::textEdited, m_editError, &QLabel::hide );

    // Enter comes only with a complete number (validator)
    connect( m_edit,     &QLineEdit::returnPressed, this, &ParTreeView::writeTyped );
    connect( m_writeBtn, &QPushButton::clicked,     this, &ParTreeView::writeTyped );

    connect( m_defaultBtn, &QPushButton::clicked, this, [this]()
    {
        const Parameter * par = parameter( m_selectedId );
        if ( nullptr == par ) return;

        m_pendingBtn = m_defaultBtn;
        m_pendingId  = m_selectedId;
        emit writeRequested( m_selectedId, par->defaultCliValue());
    });

    v->addWidget( separator());

    // Description
    QLabel * descTitle = new QLabel( "Description", m_detail );
    descTitle->setProperty( "sectionTitle", true );
    v->addWidget( descTitle );

    m_desc = new QLabel( m_detail );
    m_desc->setWordWrap( true );
    m_desc->setTextInteractionFlags( Qt::TextSelectableByMouse );
    v->addWidget( m_desc );

    // Properties, a bit apart from the description
    v->addSpacing( 12 );
    QLabel * propTitle = new QLabel( "Properties", m_detail );
    propTitle->setProperty( "sectionTitle", true );
    v->addWidget( propTitle );

    QGridLayout * grid = new QGridLayout();
    grid->setHorizontalSpacing( 12 );
    grid->setVerticalSpacing( 4 );

    auto property = [this, grid](const QString &name, const int row, QLabel **keyOut = nullptr)
    {
        QLabel * key = new QLabel( name, m_detail );
        key->setProperty( "fieldName", true );
        QLabel * val = new QLabel( m_detail );
        val->setProperty( "fieldValue", true );
        val->setTextInteractionFlags( Qt::TextSelectableByMouse );
        grid->addWidget( key, row, 0 );
        grid->addWidget( val, row, 1 );
        if ( nullptr != keyOut ) *keyOut = key;
        return val;
    };

    // Range, or Length for a string or byte array
    m_range       = property( "Range",       0, &m_rangeKey );
    m_type        = property( "Type",        1 );
    m_access      = property( "Access",      2 );
    m_persistence = property( "Persistence", 3 );
    grid->setColumnStretch( 1, 1 );
    v->addLayout( grid );

    v->addWidget( separator());

    // Other pages
    QHBoxLayout * actions = new QHBoxLayout();
    actions->setSpacing( 8 );
    m_watchBtn   = secondary( "Add to watch" );
    m_controlBtn = secondary( "Add to Control" );
    actions->addWidget( m_watchBtn );
    actions->addWidget( m_controlBtn );
    actions->addStretch( 1 );
    v->addLayout( actions );

    connect( m_readBtn,  &QPushButton::clicked, this, [this]()
    {
        m_pendingBtn = m_readBtn;
        m_pendingId  = m_selectedId;
        emit readRequested( m_selectedId );
    });
    // Their result comes back through watchResult() and controlResult()
    connect( m_watchBtn, &QPushButton::clicked, this, [this]() { emit watchRequested( m_selectedId ); });
    connect( m_controlBtn, &QPushButton::clicked, this, [this]()
    {
        emit controlRequested( m_selectedId, QRect( m_controlBtn->mapToGlobal( QPoint( 0, 0 )), m_controlBtn->size()));
    });

    return scroll;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Write the typed value (Enter or Write), only a complete number
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::writeTyped(void)
{
    if ( !m_edit->hasAcceptableInput()) return;

    const Parameter * par = parameter( m_selectedId );

    // String or byte array: checked here, the reason shows below the field;
    // the text stays and turns into the device value once it is written
    if (( nullptr != par ) && !par->isNumeric())
    {
        QString cli;
        QString error;

        if ( !par->cliValueFromInput( m_edit->text(), &cli, &error ))
        {
            m_editError->setText( error );
            m_editError->show();
            flashButton( m_writeBtn, GUICOMMON_BRAND_RED );
            return;
        }

        m_editError->hide();
        m_edit->setModified( false );
        m_pendingBtn = m_writeBtn;
        m_pendingId  = m_selectedId;
        emit writeRequested( m_selectedId, cli );
        return;
    }

    m_pendingBtn = m_writeBtn;
    m_pendingId  = m_selectedId;
    emit writeRequested( m_selectedId, m_edit->text().trimmed());
    m_edit->clear();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Slider scale of a parameter
*
*           Integers step by 1, up to PARTREE_SLIDER_MAX_STEPS steps. Floats
*           are divided into about PARTREE_SLIDER_FLOAT_STEPS steps of a
*           round size (0.001, 0.01, 0.1, 1, ...), for a range up to
*           PARTREE_SLIDER_MAX_FLOAT_RANGE. Wider or open ranges get no
*           slider (and no range bar in the tree).
*
* @param[out]   step    - Value of one slider step
* @param[out]   steps   - Number of steps, the slider range is 0..steps
* @return   true if a slider makes sense
*/
////////////////////////////////////////////////////////////////////////////////
bool ParTreeView::sliderScale(const Parameter &par, double *step, int *steps)
{
    // Numbers only (Min..Max of a string or byte array is its length)
    if ( !par.isNumeric()) return false;

    const double range = double( par.getMax()) - double( par.getMin());

    if ( !std::isfinite( range ) || ( range <= 0.0 )) return false;

    const bool integer = par.isInteger();

    if ( integer )
    {
        if ( range > PARTREE_SLIDER_MAX_STEPS ) return false;

        *step  = 1.0;
        *steps = qRound( range );
        return true;
    }

    if ( range > PARTREE_SLIDER_MAX_FLOAT_RANGE ) return false;

    *step  = qMax( 0.001, std::pow( 10.0, std::ceil( std::log10( range / PARTREE_SLIDER_FLOAT_STEPS ))));
    *steps = qMax( 1, qRound( range / *step ));
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the PAR toolbar in a card above the detail card
*
* @param[in]    toolbar - Toolbar widget (moved here), nullptr hides the card
*                         (the toolbar went back to the table)
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::setToolbar(QWidget *toolbar)
{
    if ( nullptr != toolbar ) m_toolbarLayout->addWidget( toolbar );

    m_toolbarCard->setVisible( nullptr != toolbar );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Save the value and unit column widths (on app close)
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::saveLayout(void)
{
    AppSettings::setValue( AppSettingsKey::ParTreeColumns,
                           QVariantList({ m_valueWidth, m_tree->columnWidth( eParTree_Unit ),
                                          m_rangeWidth }));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Unit column width that fits PARTREE_UNIT_MIN_TEXT
*
*           Text width in the table font plus the cell margins (8 px each
*           side in the tree, about the same in the table).
*
* @return   Width in px
*/
////////////////////////////////////////////////////////////////////////////////
int ParTreeView::unitColumnMinWidth(void)
{
    return QFontMetrics( GUICOMMON_TABLE_FONT_NORMAL ).horizontalAdvance( PARTREE_UNIT_MIN_TEXT ) + 20;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Shown parameter
*
* @param[in]    parId   - Parameter ID
* @return   Parameter, nullptr if not shown
*/
////////////////////////////////////////////////////////////////////////////////
const Parameter *ParTreeView::parameter(const QString &parId) const
{
    const auto it = m_params.constFind( parId );

    return ( m_params.constEnd() == it ) ? nullptr : &it.value();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show parameters as a tree of groupes (up to 3 levels)
*
*           Groupes come from ParameterGroupes: a groupe item holds its own
*           parameters first, then its subgroupes. The selection is kept by
*           ID when the parameter is still shown.
*
* @param[in]    params      - Device parameters, in device order
* @param[in]    onlyChanged - Only RW parameters with a non-default value
* @param[in]    flat        - No groupes: all parameters in one list, in device order
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::setParameters(const QVector<Parameter> &params, const bool onlyChanged, const bool flat)
{
    const QString keep = m_selectedId;

    m_tree->setUpdatesEnabled( false );

    // No selection signals for items about to go
    m_tree->blockSignals( true );
    m_tree->clear();
    m_tree->blockSignals( false );

    m_params.clear();
    m_items.clear();
    m_groupes.clear();

    QVector<Parameter> shown;
    for ( const Parameter &par : params )
    {
        if ( !onlyChanged || ParTreeView_IsChanged( par )) shown.append( par );
    }

    // Hide groups: every parameter a top-level row, at level 1
    if ( flat )
    {
        const QFontMetrics fm( GUICOMMON_TABLE_FONT_NORMAL );
        m_nameOffset = PARTREE_INDENT + 40;
        m_maxLevel   = 1;

        for ( const Parameter &par : std::as_const( shown ))
        {
            m_nameOffset = qMax( m_nameOffset, PARTREE_INDENT - 8 + fm.horizontalAdvance( par.getId()) + 12 );

            QTreeWidgetItem * item = new QTreeWidgetItem( m_tree );
            item->setFlags( Qt::ItemIsEnabled | Qt::ItemIsSelectable );
            item->setData( eParTree_Name, PARTREE_ID_ROLE,    par.getId());
            item->setData( eParTree_Name, PARTREE_LEVEL_ROLE, 1 );
            item->setText( eParTree_Name, par.getId() + " " + par.getName());

            m_params.insert( par.getId(), par );
            m_items.insert( par.getId(), item );
        }

        m_tree->setUpdatesEnabled( true );
        fitValueColumn();

        m_selectedId.clear();
        select( keep );
        return;
    }

    const QVector<ParameterGroupe> groupes = ParameterGroupes::build( shown );
    QHash<int, QTreeWidgetItem *>  nodeItems;

    // Names start right of the widest ID; subgroupe rows move by their
    // indent, so names of one level are in one line
    const QFontMetrics fm( GUICOMMON_TABLE_FONT_NORMAL );
    m_nameOffset = PARTREE_INDENT + 40;
    m_maxLevel   = 1;
    for ( int node = 1; node < groupes.size(); node++ )
    {
        if ( !groupes[node].rows.isEmpty()) m_maxLevel = qMax( m_maxLevel, groupes[node].level );

        for ( const int i : groupes[node].rows )
        {
            m_nameOffset = qMax( m_nameOffset, PARTREE_INDENT - 8 + fm.horizontalAdvance( shown[i].getId()) + 12 );
        }
    }

    for ( const int node : ParameterGroupes::order( groupes ))
    {
        const ParameterGroupe & g      = groupes[node];
        QTreeWidgetItem *       parent = nodeItems.value( g.parent, nullptr );
        QTreeWidgetItem *       groupe = ( nullptr != parent ) ? new QTreeWidgetItem( parent )
                                                               : new QTreeWidgetItem( m_tree );
        groupe->setFlags( Qt::ItemIsEnabled );
        groupe->setData( eParTree_Name, PARTREE_GROUPE_ROLE, g.key );
        groupe->setData( eParTree_Name, PARTREE_NAME_ROLE,   g.name );
        groupe->setData( eParTree_Name, PARTREE_LEVEL_ROLE,  g.level );
        groupe->setText( eParTree_Name, g.name );
        groupe->setFirstColumnSpanned( true );
        nodeItems.insert( node, groupe );
        m_groupes.insert( g.key, groupe );

        for ( const int i : g.rows )
        {
            const Parameter & par = shown[i];

            QTreeWidgetItem * item = new QTreeWidgetItem( groupe );
            item->setFlags( Qt::ItemIsEnabled | Qt::ItemIsSelectable );
            item->setData( eParTree_Name, PARTREE_ID_ROLE,    par.getId());
            item->setData( eParTree_Name, PARTREE_LEVEL_ROLE, g.level );
            item->setText( eParTree_Name, par.getId() + " " + par.getName());

            m_params.insert( par.getId(), par );
            m_items.insert( par.getId(), item );
        }
    }

    for ( QTreeWidgetItem * groupe : std::as_const( m_groupes ))
    {
        updateGroupeCount( groupe );
    }

    m_tree->setUpdatesEnabled( true );

    // HEX/BIN formats stay over a rebuild
    fitValueColumn();

    m_selectedId.clear();
    select( keep );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Apply search text and collapsed groupes
*
*           Same rules as the table: search matches ID, name, description
*           and groupe name (case insensitive; a groupe name match shows all
*           below it), hides the rest and shows matching groupes expanded;
*           without search the collapsed groupes are closed.
*
* @param[in]    text        - Search text, trimmed
* @param[in]    collapsed   - Keys (full paths) of collapsed groupes
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::applyFilter(const QString &text, const QSet<QString> &collapsed)
{
    m_searching = !text.isEmpty();

    // Bulk change: no expand animation, one repaint
    m_tree->setAnimated( false );
    m_tree->setUpdatesEnabled( false );

    // From the invisible root: top-level groupes, or the rows of Hide groups
    filterGroupe( m_tree->invisibleRootItem(), text, collapsed, false );

    m_tree->setUpdatesEnabled( true );
    m_tree->setAnimated( true );

    // Keep the selected parameter in view, only when all groupes above it
    // are open: scrollToItem() opens collapsed parents
    QTreeWidgetItem * item = m_items.value( m_selectedId, nullptr );
    bool open = ( nullptr != item ) && !item->isHidden();
    for ( QTreeWidgetItem * g = open ? item->parent() : nullptr; nullptr != g; g = g->parent())
    {
        open = open && g->isExpanded();
    }
    if ( open ) m_tree->scrollToItem( item );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Search and collapse state of one groupe and everything below it
*
* @param[in]    groupe      - Groupe item
* @param[in]    text        - Search text, trimmed
* @param[in]    collapsed   - Keys of collapsed groupes
* @param[in]    parentMatch - A groupe above matches the search
* @return   true if anything below matches (always true without search)
*/
////////////////////////////////////////////////////////////////////////////////
bool ParTreeView::filterGroupe(QTreeWidgetItem *groupe, const QString &text, const QSet<QString> &collapsed,
                               const bool parentMatch)
{
    const QString key         = groupe->data( eParTree_Name, PARTREE_GROUPE_ROLE ).toString();
    const QString name        = groupe->data( eParTree_Name, PARTREE_NAME_ROLE ).toString();
    const bool    groupeMatch = parentMatch || ( m_searching && name.contains( text, Qt::CaseInsensitive ));
    bool          anyMatch    = false;
    bool          odd         = false;

    for ( int c = 0; c < groupe->childCount(); c++ )
    {
        QTreeWidgetItem * item = groupe->child( c );
        const QString     id   = item->data( eParTree_Name, PARTREE_ID_ROLE ).toString();

        // Subgroupe
        if ( id.isEmpty())
        {
            anyMatch = filterGroupe( item, text, collapsed, groupeMatch ) || anyMatch;
            continue;
        }

        const Parameter * par   = parameter( id );
        const bool        match = ( nullptr != par )
                               && ( !m_searching || groupeMatch
                                 || par->getId().contains( text, Qt::CaseInsensitive )
                                 || par->getName().contains( text, Qt::CaseInsensitive )
                                 || par->getDescribtion().contains( text, Qt::CaseInsensitive )
                                 || par->getGroupe().contains( text, Qt::CaseInsensitive ));

        item->setHidden( !match );

        // Stripes restart at each groupe, hidden rows do not break them
        if ( match )
        {
            item->setData( eParTree_Name, PARTREE_ODD_ROLE, odd );
            odd = !odd;
        }

        anyMatch = anyMatch || match;
    }

    // The invisible root is no groupe bar
    if ( groupe != m_tree->invisibleRootItem())
    {
        groupe->setHidden( m_searching && !anyMatch );
        groupe->setExpanded( m_searching || !collapsed.contains( key ));
    }

    return anyMatch;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameter value changed on the device (read, write, CTRL)
*
* @param[in]    parId   - Parameter ID
* @param[in]    value   - Value text from the device
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::setValue(const QString &parId, const QString &value)
{
    auto it = m_params.find( parId );
    if ( m_params.end() == it ) return;

    it.value().setValueStr( value );
    if ( m_format.contains( parId )) fitValueColumn();

    // Counts of the groupe and every groupe above it
    QTreeWidgetItem * item = m_items.value( parId, nullptr );
    for ( QTreeWidgetItem * g = ( nullptr != item ) ? item->parent() : nullptr; nullptr != g; g = g->parent())
    {
        updateGroupeCount( g );
    }

    m_tree->viewport()->update();

    if ( parId == m_selectedId ) showDetail();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show a value as DEC, HEX or BIN
*
*           Kept by ID, also for parameters not shown (table view, filter),
*           and over new values and setParameters. The value column widens
*           to fit the text; BIN also shows the bits in the detail card.
*
* @param[in]    parId   - Parameter ID
* @param[in]    format  - ParameterFormat
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::setDisplayFormat(const QString &parId, const int format)
{
    if ( ePARAMETER_FORMAT_DEC == format ) m_format.remove( parId );
    else                                   m_format.insert( parId, format );

    if ( !m_params.contains( parId )) return;

    fitValueColumn();
    m_tree->viewport()->update();

    if ( parId == m_selectedId ) showDetail();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value text as shown
*
* @param[in]    parId   - Parameter ID
* @return   Shown text, empty if the parameter is not shown
*/
////////////////////////////////////////////////////////////////////////////////
QString ParTreeView::displayText(const QString &parId) const
{
    const Parameter * par = parameter( parId );

    return ( nullptr == par ) ? QString() : par->formatText( m_format.value( parId, ePARAMETER_FORMAT_DEC ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Flash a parameter row (read/write feedback) until clearFlash()
*
* @param[in]    parId   - Parameter ID
* @param[in]    color   - Row background, GUICOMMON_TABLE_BG_*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::flash(const QString &parId, const QColor &color)
{
    // The button that sent the request: green when it worked, else red
    if (( nullptr != m_pendingBtn ) && ( parId == m_pendingId ))
    {
        const bool ok = ( GUICOMMON_TABLE_BG_SUCCESS == color );
        flashButton( m_pendingBtn, ok ? GUICOMMON_BRAND_GREEN : GUICOMMON_BRAND_RED );

        m_pendingBtn = nullptr;
        m_pendingId.clear();
    }

    QTreeWidgetItem * item = m_items.value( parId, nullptr );
    if ( nullptr == item ) return;

    item->setData( eParTree_Name, PARTREE_FLASH_ROLE, color );
    m_tree->viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Flash a detail button for PARTREE_BUTTON_FLASH_MS
*
* @param[in]    btn     - Button
* @param[in]    color   - Background: success, warning or Red
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::flashButton(QPushButton *btn, const QColor &color)
{
    if (( nullptr != m_flashedBtn ) && ( m_flashedBtn != btn )) resetPushButtonBgColor( m_flashedBtn );

    changePushButtonBgColor( btn, color );
    m_flashedBtn = btn;
    m_btnTimer->start();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Result of Add to watch: green added, yellow already watched,
*           red not added (watch full or recording)
*
* @param[in]    parId   - Parameter ID
* @param[in]    result  - GuiCommonAddResult
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::watchResult(const QString &parId, const int result)
{
    if ( parId != m_selectedId ) return;

    flashButton( m_watchBtn, GuiCommonAddResultColor( result ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Result of Add to / Remove from Control: green done, yellow
*           already there, red failed
*
* @param[in]    parId   - Parameter ID
* @param[in]    result  - GuiCommonAddResult
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::controlResult(const QString &parId, const int result)
{
    if ( parId != m_selectedId ) return;

    flashButton( m_controlBtn, GuiCommonAddResultColor( result ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    End every row flash
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::clearFlash(void)
{
    for ( QTreeWidgetItem * item : std::as_const( m_items ))
    {
        if ( item->data( eParTree_Name, PARTREE_FLASH_ROLE ).isValid())
        {
            item->setData( eParTree_Name, PARTREE_FLASH_ROLE, QVariant());
        }
    }

    // The data change repaints only the first column; the flash colour is
    // painted in every column, so the whole row stayed half coloured
    m_tree->viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Select a parameter
*
* @param[in]    parId   - Parameter ID, not shown or empty clears the selection
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::select(const QString &parId)
{
    QTreeWidgetItem * item = m_items.value( parId, nullptr );

    if ( nullptr == item )
    {
        m_tree->clearSelection();

        if ( !m_selectedId.isEmpty())
        {
            m_selectedId.clear();
            emit selected( m_selectedId );
        }

        showDetail();
        return;
    }

    m_tree->setCurrentItem( item );
    m_tree->scrollToItem( item );

    // Same ID again (rebuilt tree): the panel shows the new values
    showDetail();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Port opened or closed: inputs follow
*
* @param[in]    open    - Port open
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::setPortOpen(const bool open)
{
    m_portOpen = open;
    m_sliderTimer->stop();
    updateEnabled();

    // Switches in the rows are drawn disabled
    m_tree->viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameters with a control on the CTRL page
*
* @param[in]    parIds  - Parameter IDs
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::setControlIds(const QSet<QString> &parIds)
{
    m_controlIds = parIds;
    showDetail();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Icons of the collapse all and expand all buttons (the table's)
*
* @param[in]    collapse    - Collapse all icon
* @param[in]    expand      - Expand all icon
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::setCollapseAllIcons(const QIcon &collapse, const QIcon &expand)
{
    m_collapseAllBtn->setIcon( collapse );
    m_expandAllBtn->setIcon( expand );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Focus the typed value field of a RW parameter
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::focusValueField(void)
{
    if ( m_edit->isVisible() && m_edit->isEnabled())
    {
        m_edit->setFocus();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value column at the user's width, wider when a DEC/HEX/BIN text
*           needs more
*
*           It widens only as far as the names keep PARTREE_NAME_MIN_W; a
*           longer text (32 bits as BIN in a narrow tree) is cut on the left,
*           the detail card shows all its bits.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::fitValueColumn(void)
{
    // Names matter more than the range bars: hide these when it gets narrow
    const int names = m_tree->viewport()->width() - m_valueWidth - m_tree->columnWidth( eParTree_Unit )
                      - m_rangeWidth - m_tree->columnWidth( eParTree_Buttons ) - m_nameOffset
                      - PARTREE_LEVEL_INDENT * ( m_maxLevel - 1 );
    const bool hide = ( names < PARTREE_NAME_RANGE_W );
    if ( hide != m_tree->isColumnHidden( eParTree_Range )) m_tree->setColumnHidden( eParTree_Range, hide );

    // Changed values are drawn bold: measure bold
    const QFontMetrics fm( GUICOMMON_TABLE_FONT_SEL );
    int need = 0;

    for ( auto it = m_format.constBegin(); it != m_format.constEnd(); ++it )
    {
        // HEX/BIN only for numbers (a string or byte array keeps the width)
        const Parameter * par = parameter( it.key());
        if (( nullptr != par ) && par->isNumeric()) need = qMax( need, fm.horizontalAdvance( par->formatText( it.value())) + 20 );
    }

    // Width left after the other columns and the names
    const int others = m_tree->columnWidth( eParTree_Unit ) + m_tree->columnWidth( eParTree_Range )
                     + m_tree->columnWidth( eParTree_Buttons );
    const int room   = m_tree->viewport()->width() - others - m_nameOffset
                     - PARTREE_LEVEL_INDENT * ( m_maxLevel - 1 ) - PARTREE_NAME_MIN_W;

    const int width = qMax( m_valueWidth, qMin( need, room ));
    if ( width == m_tree->columnWidth( eParTree_Value )) return;

    m_fittingValue = true;
    m_tree->setColumnWidth( eParTree_Value, width );
    m_fittingValue = false;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show a string or byte array value in the detail panel
*
*           A byte array that holds bytes: its length, the Bytes/Bits switch
*           and the bytes in the view kept for it. A string, an empty byte
*           array or one that is not hex: the text in its own label (full
*           width, wraps, keeps its spaces; a long one in a smaller font).
*
* @param[in]    par     - Selected parameter (string or byte array)
* @param[in]    changed - Value differs from the default (accent text)
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::showDetailValue(const Parameter &par, const bool changed)
{
    const char * color = changed ? "#62b6d9" : GUICOMMON_TEXT_NORMAL;

    QByteArray bytes;
    const bool tiles = par.getBytes( &bytes ) && !bytes.isEmpty();

    m_byteBar->setVisible( tiles );
    m_byteView->setVisible( tiles );
    m_valueLong->setVisible( !tiles );

    if ( tiles )
    {
        const bool bitRows = m_byteBits.contains( par.getId());

        m_byteCount->setText( QString( "%1 %2" ).arg( bytes.size()).arg(( 1 == bytes.size()) ? "byte" : "bytes" ));
        m_bytesBtn->setChecked( !bitRows );
        m_bitsBtn->setChecked( bitRows );
        m_byteView->setBytes( bytes, bitRows, QColor( color ));
        m_byteView->setEditable( m_portOpen && par.getAccess());
        return;
    }

    const QString text = displayText( par.getId());

    if ( text.isEmpty())
    {
        m_valueLong->setText( QString( "<span style='color:%1'>empty</span>" ).arg( GUICOMMON_TEXT_DIM ));
    }
    else
    {
        m_valueLong->setText( QString( "<span style='color:%1; white-space:pre-wrap;%3'>%2</span>" )
                              .arg( color, text.toHtmlEscaped(), ( text.size() > 24 ) ? " font-size:11pt;" : "" ));
    }

    static_cast<ParTreeView_WrapLabel *>( m_valueLong )->fit();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Fill the detail panel with the selected parameter
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::showDetail(void)
{
    const Parameter * par = parameter( m_selectedId );

    m_hint->setVisible( nullptr == par );
    m_detail->setVisible( nullptr != par );

    if ( nullptr == par ) return;

    const bool rw      = par->getAccess();
    const bool changed = ParTreeView_IsChanged( *par );
    const QString unit = par->getUnit();

    m_path->setText( QString( "%1  ·  ID %2" ).arg( par->getGroupePath().join( " / " ), par->getId()));
    m_name->setText( par->getName());

    // While the slider is dragged or about to write, values that come in
    // (e.g. CTRL reads) do not move it or the shown value
    const bool sliding = m_sliderBox->isVisible() && ( m_slider->isSliderDown() || m_sliderTimer->isActive());

    // Changed values in accent light, others (read-only too) in normal text
    const char * color = changed ? "#62b6d9" : GUICOMMON_TEXT_NORMAL;
    // BIN: the number, its bits below (numbers only)
    const bool numeric = par->isNumeric();
    const bool bits    = numeric && ( ePARAMETER_FORMAT_BIN == m_format.value( m_selectedId, ePARAMETER_FORMAT_DEC ));

    // A string or byte array below the name, over the full width
    // (showDetailValue)
    m_value->setVisible( numeric );
    if ( numeric )
    {
        m_valueLong->hide();
        m_byteBar->hide();
        m_byteView->hide();
    }

    if ( !sliding )
    {
        if ( numeric )
        {
            const QString text = bits ? par->getValueStr() : displayText( m_selectedId );
            m_value->setText( QString( "<span style='color:%1'>%2</span>" ).arg( color, text.toHtmlEscaped()));
        }
        else
        {
            showDetailValue( *par, changed );
        }
    }
    m_bits->setVisible( bits );
    if ( bits ) m_bits->setBits( par->rawBits(), par->bitWidth());
    m_unit->setText( unit );

    // Default of a string or byte array shortened, all of it in the tooltip
    QString def = numeric ? ParTreeView_Number( par->getDef()) : par->defaultText();
    m_default->setToolTip( numeric ? QString() : def );
    if ( !numeric && ( def.size() > 24 )) def = def.left( 24 ) + QChar( 0x2026 );
    if ( !numeric && def.isEmpty())      def = "empty";
    m_default->setText( "default " + ParTreeView_WithUnit( def, unit ));

    // Slider, RW only (a 0..1 parameter too, with two positions)
    double step  = 0.0;
    int    steps = 0;
    const bool slider = rw && sliderScale( *par, &step, &steps );

    m_sliderBox->setVisible( slider );

    if ( slider && !sliding )
    {
        auto position = [par, step, steps](const double value)
        {
            return qBound( 0, int( std::lround(( value - par->getMin()) / step )), steps );
        };

        m_sliderStep = step;
        m_slider->blockSignals( true );
        m_slider->setRange( 0, steps );
        m_slider->setSingleStep( 1 );
        m_slider->setPageStep( qMax( 1, steps / 10 ));
        m_slider->setValue( position( par->getValue()));
        m_slider->setDefaultPosition( position( par->getDef()));
        m_slider->blockSignals( false );

        m_sliderMin->setText( ParTreeView_WithUnit( ParTreeView_Number( par->getMin()), unit ));
        m_sliderMax->setText( ParTreeView_WithUnit( ParTreeView_Number( par->getMax()), unit ));
    }

    // Typed value, RW only
    const bool typed = rw;
    for ( QWidget * w : std::initializer_list<QWidget *>{ m_edit, m_editUnit, m_writeBtn })
    {
        w->setVisible( typed );
    }
    m_defaultBtn->setVisible( rw );

    // Read below Write; without the typed value in the first row, left of Set to default
    QGridLayout * grid = static_cast<QGridLayout *>( m_editRow->layout());
    grid->removeWidget( m_readBtn );
    grid->removeWidget( m_defaultBtn );
    grid->addWidget( m_readBtn,    typed ? 1 : 0, typed ? 2 : 3 );
    grid->addWidget( m_defaultBtn, 0,             typed ? 3 : 4 );
    grid->setColumnStretch( 0, typed ? 1 : 0 );
    grid->setColumnStretch( 2, typed ? 0 : 1 );
    m_editUnit->setText( unit );
    m_validator->setRegularExpression( QRegularExpression( par->editorPattern()));

    // A string or byte array starts from its value, to be edited: filled for
    // another parameter, or with a new value while the text is not edited
    if ( typed && !numeric )
    {
        if (( m_editFilledId != m_selectedId ) || !m_edit->isModified())
        {
            m_edit->setText( par->displayText());
            m_edit->setCursorPosition( 0 );
            m_editFilledId = m_selectedId;
        }
        m_edit->setAlignment( Qt::AlignLeft | Qt::AlignVCenter );
    }
    else
    {
        if ( !m_editFilledId.isEmpty())
        {
            m_edit->clear();
            m_editFilledId.clear();
        }
        m_edit->setAlignment( Qt::AlignRight | Qt::AlignVCenter );
    }

    // Description and properties; Min..Max of a string or byte array is its
    // length as configured, shown as Length instead of Range
    m_desc->setText( par->getDescribtion().isEmpty() ? QString( "No description" ) : par->getDescribtion());
    if ( par->isString() || par->isByteArray())
    {
        m_rangeKey->setText( "Length" );
        m_range->setText( par->lengthText());
    }
    else
    {
        m_rangeKey->setText( "Range" );
        m_range->setText( ParTreeView_WithUnit( ParTreeView_Number( par->getMin()) + "  ..  "
                                              + ParTreeView_Number( par->getMax()), unit ));
    }
    m_type->setText( par->getTypeStr().toUpper());
    m_access->setText( par->getAccessStr());
    m_persistence->setText( par->getPersistance() ? "YES" : "NO" );

    m_controlBtn->setText( m_controlIds.contains( par->getId()) ? "Remove from Control" : "Add to Control" );

    updateEnabled();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Update the "N" or "N · M changed" text of a groupe bar
*
*           Counts every parameter below the groupe, subgroupes included,
*           so a collapsed groupe still tells how much it holds.
*
* @param[in]    groupe  - Groupe item
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::updateGroupeCount(QTreeWidgetItem *groupe)
{
    if ( nullptr == groupe ) return;

    int total   = 0;
    int changed = 0;

    QList<QTreeWidgetItem *> pending{ groupe };
    while ( !pending.isEmpty())
    {
        QTreeWidgetItem * g = pending.takeLast();

        for ( int c = 0; c < g->childCount(); c++ )
        {
            QTreeWidgetItem * child = g->child( c );
            const QString     id    = child->data( eParTree_Name, PARTREE_ID_ROLE ).toString();

            if ( id.isEmpty())
            {
                pending.append( child );
                continue;
            }

            const Parameter * par = parameter( id );
            total++;
            if (( nullptr != par ) && ParTreeView_IsChanged( *par )) changed++;
        }
    }

    const QString count = ( changed > 0 )
                        ? QString( "%1  ·  %2 changed" ).arg( total ).arg( changed )
                        : QString::number( total );

    groupe->setData( eParTree_Name, PARTREE_COUNT_ROLE,   count );
    groupe->setData( eParTree_Name, PARTREE_CHANGED_ROLE, changed );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Enable the detail inputs while the port is open
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::updateEnabled(void)
{
    for ( QWidget * w : std::initializer_list<QWidget *>{ m_slider, m_edit, m_writeBtn, m_defaultBtn,
                                                         m_readBtn, m_watchBtn, m_controlBtn })
    {
        w->setEnabled( m_portOpen );
    }

    // Watch and Control take numbers only
    const Parameter * par = parameter( m_selectedId );

    // Bits and bytes of a RW byte array change only while the port is open
    if ( nullptr != m_byteView ) m_byteView->setEditable( m_portOpen && ( nullptr != par ) && par->getAccess());

    if (( nullptr != par ) && !par->isNumeric())
    {
        m_watchBtn->setEnabled( false );
        m_controlBtn->setEnabled( false );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Click on a groupe bar: the groupe collapses or expands
*
* @param[in]    item    - Clicked item
* @param[in]    column  - Clicked column
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::itemClicked(QTreeWidgetItem *item, const int column)
{
    // Groupes fold only on their arrow (eventFilter)
    (void) item;
    (void) column;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Fold arrows of the groupe headers: hover, pointing hand, clicks
*
*           A press (or double click) on an arrow opens or closes its groupe
*           and goes no further, so it never selects. Anywhere else on a
*           header nothing happens and the selected parameter stays.
*
* @param[in]    watched - Tree viewport
* @param[in]    event   - Event
* @return   true if the event was used here
*/
////////////////////////////////////////////////////////////////////////////////
bool ParTreeView::eventFilter(QObject *watched, QEvent *event)
{
    if (( nullptr == m_tree ) || ( watched != m_tree->viewport())) return QWidget::eventFilter( watched, event );

    // Groupe row whose arrow is at a viewport position
    const auto arrowAt = [this](const QPoint &pos) -> QModelIndex
    {
        const QModelIndex index = m_tree->indexAt( pos ).siblingAtColumn( eParTree_Name );
        if ( !index.isValid() || !index.data( PARTREE_ID_ROLE ).toString().isEmpty()) return QModelIndex();

        const int   width = m_tree->viewport()->width();
        const QRect vr    = m_tree->visualRect( index );
        const bool  top   = ( index.data( PARTREE_LEVEL_ROLE ).toInt() <= 1 );
        const QRect box   = QRect( 0, vr.top(), width, vr.height())
                            .adjusted( 0, ( top && ParTreeView_HasGap( index )) ? PARTREE_BLOCK_GAP : 0, 0, 0 );

        return ParTreeView_ArrowRect( box, width ).contains( pos ) ? index : QModelIndex();
    };

    switch ( event->type())
    {
        case QEvent::MouseMove:
        {
            const QModelIndex hover = arrowAt( static_cast<QMouseEvent *>( event )->position().toPoint());
            if ( QPersistentModelIndex( hover ) != m_hoverArrow )
            {
                m_hoverArrow = hover;
                m_tree->viewport()->setCursor( hover.isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor );
                m_tree->viewport()->update();
            }
            break;
        }

        case QEvent::Leave:
            if ( m_hoverArrow.isValid())
            {
                m_hoverArrow = QPersistentModelIndex();
                m_tree->viewport()->unsetCursor();
                m_tree->viewport()->update();
            }
            break;

        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        {
            QMouseEvent * mouse = static_cast<QMouseEvent *>( event );
            if ( Qt::LeftButton != mouse->button()) break;

            // Not on a groupe header: the tree handles it (selection)
            const QPoint      pos = mouse->position().toPoint();
            const QModelIndex hit = m_tree->indexAt( pos ).siblingAtColumn( eParTree_Name );
            if ( !hit.isValid() || !hit.data( PARTREE_ID_ROLE ).toString().isEmpty()) break;

            // On a header: only the arrow folds; elsewhere nothing happens
            // (the selected parameter stays selected)
            const QModelIndex arrow = arrowAt( pos );
            QTreeWidgetItem * groupe = arrow.isValid() ? m_tree->itemFromIndex( arrow ) : nullptr;
            if ( nullptr != groupe ) toggleGroupe( groupe );
            m_tree->viewport()->update();
            return true;
        }

        default:
            break;
    }

    return QWidget::eventFilter( watched, event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Double click: parameter is read from the device (as in the table)
*
*           A second click on a groupe within the double-click time arrives
*           here instead of itemClicked, it toggles the groupe back.
*
* @param[in]    item    - Clicked item
* @param[in]    column  - Clicked column
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::itemDoubleClicked(QTreeWidgetItem *item, const int column)
{
    (void) column;

    const QString id = item->data( eParTree_Name, PARTREE_ID_ROLE ).toString();

    // Groupes fold only on their arrow (eventFilter)
    if ( id.isEmpty()) return;

    if ( !m_portOpen ) return;

    emit readRequested( id );
    focusValueField();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Collapse or expand a groupe (not while searching)
*
* @param[in]    groupe  - Groupe item
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::toggleGroupe(QTreeWidgetItem *groupe)
{
    if ( m_searching ) return;

    const bool collapse = groupe->isExpanded();

    // Closing a groupe closes its subgroupes too, so they open closed
    if ( collapse )
    {
        QList<QTreeWidgetItem *> pending;
        for ( int c = 0; c < groupe->childCount(); c++ ) pending.append( groupe->child( c ));

        while ( !pending.isEmpty())
        {
            QTreeWidgetItem * item = pending.takeLast();
            if ( !item->data( eParTree_Name, PARTREE_ID_ROLE ).toString().isEmpty()) continue;

            item->setExpanded( false );
            emit groupeToggled( item->data( eParTree_Name, PARTREE_GROUPE_ROLE ).toString(), true );

            for ( int c = 0; c < item->childCount(); c++ ) pending.append( item->child( c ));
        }
    }

    groupe->setExpanded( !collapse );
    emit groupeToggled( groupe->data( eParTree_Name, PARTREE_GROUPE_ROLE ).toString(), collapse );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value of a slider position
*
* @param[in]    pos     - Slider position
* @return   Value, the last position is exactly the maximum
*/
////////////////////////////////////////////////////////////////////////////////
double ParTreeView::sliderValue(const int pos) const
{
    const Parameter * par = parameter( m_selectedId );
    if ( nullptr == par ) return 0.0;

    if ( pos >= m_slider->maximum()) return par->getMax();

    return par->getMin() + pos * m_sliderStep;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Slider moved: show the value; keys and groove clicks write later
*
* @param[in]    pos     - Slider position
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::sliderMoved(const int pos)
{
    const Parameter * par = parameter( m_selectedId );
    if ( nullptr == par ) return;

    const int decimals = qMax( 0, int( -std::floor( std::log10( m_sliderStep ))));

    m_value->setText( QString( "<span style='color:%1'>%2</span>" )
                      .arg( GUICOMMON_TEXT_NORMAL, QString::number( sliderValue( pos ), 'f', decimals )));

    // A drag writes when released
    if ( !m_slider->isSliderDown()) m_sliderTimer->start();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Write the slider value, unless it is the device value already
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ParTreeView::writeSlider(void)
{
    const Parameter * par = parameter( m_selectedId );
    if (( nullptr == par ) || !m_portOpen ) return;

    const double value    = sliderValue( m_slider->value());
    const bool   integer  = par->isInteger();
    const int    decimals = qMax( 0, int( -std::floor( std::log10( m_sliderStep ))));
    const QString text    = integer ? par->toCliValue( value ) : QString::number( value, 'f', decimals );

    if ( text.toDouble() == double( par->getValue())) return;

    m_pendingBtn = nullptr;
    emit writeRequested( m_selectedId, text );
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
