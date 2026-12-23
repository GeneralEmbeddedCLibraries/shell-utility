// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ParMenu.cpp
*@brief     Device Parameters Settings Manu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup "PAR_MENU"
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "ParMenu.h"
#include "ui_ParMenu.h"

// Common
#include "GuiCommon.h"

#include <QMenu>
#include <QGuiApplication>
#include <QScreen>
#include <QGridLayout>
#include "ControlMenu.h"
#include "ParTreeView.h"
#include "core/AppSettings.h"
#include "core/ParameterGroupes.h"
#include <QRegularExpressionValidator>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QTextStream>
#include <QDebug>
#include <cmath>
#include <QHash>
#include <QPainter>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QVariantAnimation>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 * @brief Parameter table columns
 */
typedef enum
{
    eParTable_Id = 0,           /**<Parameter ID */
    eParTable_Name,             /**<Parameter name */
    eParTable_Value,            /**<Parameter value */
    eParTable_Unit,             /**<Parameter unit */
    eParTable_Describtion,      /**<Parameter access */

    eParTableNumOf,
} ParTableColOpt_t;

// Groupe row expansion (0.0 collapsed .. 1.0 expanded), drives the chevron
#define PARMENU_GROUPE_ROLE         ( Qt::UserRole + 1 )

// Table row height, rows with wrapped description grow above it
#define PARMENU_ROW_HEIGHT          ( 28 )


// Parameter row matches search text (bool, on the ID item)
#define PARMENU_MATCH_ROLE          ( Qt::UserRole + 2 )

// Groupe rows (name item): full groupe path (key) and level 1..3
#define PARMENU_GROUPE_KEY_ROLE     ( Qt::UserRole + 3 )
#define PARMENU_GROUPE_LEVEL_ROLE   ( Qt::UserRole + 4 )

// Subgroupe names are indented this much per level
#define PARMENU_LEVEL_INDENT        ( 16 )

// Every row (ID item): groupe level for the side rails of subgroupes
#define PARMENU_RAIL_ROLE           ( Qt::UserRole + 5 )

/**
 *  ID item of the selected row: the delegate draws the accent edge at its left
 */
#define PARMENU_CURRENT_ROLE        ( Qt::UserRole + 6 )

// Response timeout of one par_set during CSV import
#define PARMENU_IMPORT_TIMEOUT_MS   ( 1000 )

// Add to Control menu to its button, in px
#define PARMENU_CONTROL_MENU_GAP    ( 4 )

// CTRL request: response timeout, retry while a PAR command runs, and the
// time without a line after which a PAR command counts as unanswered
#define PARMENU_CONTROL_TIMEOUT_MS  ( 1000 )
#define PARMENU_CONTROL_RETRY_MS    ( 100 )
#define PARMENU_CMD_STALE_MS        ( 2000 )

// Search runs this long after the last keystroke
#define PARMENU_SEARCH_DELAY_MS     ( 150 )

// Groupe collapse/expand animation duration
#define PARMENU_GROUPE_ANIM_MS      ( 250 )

// Queued par_set writes are retried this often while a PAR command waits
#define PARMENU_WRITE_RETRY_MS      ( 100 )

// Line between groupe bars, so collapsed groupes do not merge into one block
constexpr QColor PARMENU_GROUPE_SEPARATOR( 0x1e, 0x1e, 0x1e );

/**
 * @brief Draws groupe bar separators and the collapse/expand chevron
 */
class ParMenu_GroupeDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        // No hover highlight (mouse tracking is on for the groupe cursor),
        // rows are highlighted only when clicked
        QStyleOptionViewItem opt( option );
        opt.state &= ~QStyle::State_MouseOver;

        // Only groupe rows carry the expansion (in the description column)
        const QVariant expansion = index.siblingAtColumn( eParTable_Describtion ).data( PARMENU_GROUPE_ROLE );

        // Subgroupe names indented by level: bar colour over the whole
        // cell first, the name in the narrower rect
        const int level = index.siblingAtColumn( eParTable_Name ).data( PARMENU_GROUPE_LEVEL_ROLE ).toInt();
        if ( expansion.isValid() && ( eParTable_Name == index.column()) && ( level > 1 ))
        {
            painter->fillRect( option.rect, index.data( Qt::BackgroundRole ).value<QBrush>());
            opt.rect.adjust( PARMENU_LEVEL_INDENT * ( level - 1 ), 0, 0, 0 );
        }

        // Side rails of subgroupes in the ID column, the ID moves right of them
        const int rails = ( eParTable_Id == index.column()) ? index.data( PARMENU_RAIL_ROLE ).toInt() : 0;
        if ( rails > 1 )
        {
            painter->fillRect( option.rect, index.data( Qt::BackgroundRole ).value<QBrush>());
            opt.rect.adjust( GuiCommonGroupeRailsWidth( rails ) + 2, 0, 0, 0 );
        }

        QStyledItemDelegate::paint( painter, opt, index );

        if ( rails > 1 ) GuiCommonPaintGroupeRails( painter, option.rect, rails );

        // Selected parameter: accent edge at the left end of the row
        if (( eParTable_Id == index.column()) && index.data( PARMENU_CURRENT_ROLE ).toBool())
        {
            painter->fillRect( QRect( option.rect.left(), option.rect.top(), GUICOMMON_TABLE_EDGE_W, option.rect.height()),
                               GUICOMMON_TABLE_EDGE_CURRENT );
        }

        if ( !expansion.isValid())
            return;

        painter->save();
        painter->setPen( QPen( PARMENU_GROUPE_SEPARATOR, 1.0 ));
        painter->drawLine( option.rect.topLeft(), option.rect.topRight());
        painter->restore();

        if ( eParTable_Describtion != index.column())
            return;

        // Points right when collapsed, turns down while expanding
        const qreal half = 4.0;

        painter->save();
        painter->setRenderHint( QPainter::Antialiasing );
        painter->setClipRect( option.rect );
        painter->translate( option.rect.right() - 18.0, option.rect.center().y() + 0.5 );
        painter->rotate( expansion.toReal() * 90.0 );
        painter->setPen( QPen( index.data( Qt::ForegroundRole ).value<QBrush>().color(), 2.0,
                               Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ));
        painter->drawPolyline( QPolygonF({ QPointF( -half / 2, -half ), QPointF( half / 2, 0 ), QPointF( -half / 2, half ) }));
        painter->restore();
    }
};

/**
 *  Various commands
 */
enum
{
    ePAR_CMD_IDLE = 0,
    ePAR_CMD_STATUS,
    ePAR_CMD_WRITE,
    ePAR_CMD_READ,
    ePAR_CMD_STORE,
    ePAR_CMD_IMPORT,            /**< par_set writes of a CSV import */

    ePAR_CMD_NUM_OF,
};

////////////////////////////////////////////////////////////////////////////////
// Variables
////////////////////////////////////////////////////////////////////////////////

/**
 * Parameters commands
 */
const QString gs_par_cmd[ePAR_CMD_NUM_OF] =
{
    "", "par_info", "par_set", "par_get", "par_save", "par_set",
};


////////////////////////////////////////////////////////////////////////////////
// Function prototypes
////////////////////////////////////////////////////////////////////////////////
static QTableWidgetItem* getTableItem(const QTableWidget * table, int row, int col);
static QIcon collapseAllIcon(void);
static QIcon expandAllIcon(void);
static inline QString fmtVal(float v, const QString& unit);
static inline QString typeToString(int t);

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Get table item
*
* @param[in]    table   - Table
* @param[in]    row     - Row in table
* @param[in]    color   - Color of row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
static QTableWidgetItem* getTableItem(const QTableWidget * table, int row, int col)
{
    if (!table) return nullptr;
    if (row < 0 || row >= table->rowCount()) return nullptr;
    if (col < 0 || col >= table->columnCount()) return nullptr;
    return table->item(row, col); // may be nullptr if the cell wasn't created
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Collapse all icon
*
*               A box with a minus in front of a second box. Drawn at twice
*               the shown size for high DPI, in the column title colour.
*
* @return       Icon
*/
////////////////////////////////////////////////////////////////////////////////
static QIcon collapseAllIcon(void)
{
    QPixmap pix( 36, 36 );
    pix.fill( Qt::transparent );

    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing );
    p.setPen( QPen( GUICOMMON_BRAND_GRAY_DIM, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ));

    // Front box with the minus
    p.drawRoundedRect( QRectF( 5, 5, 21, 21 ), 3, 3 );
    p.drawLine( QPointF( 10.5, 15.5 ), QPointF( 20.5, 15.5 ));

    // Edges of the box behind it
    p.drawPolyline( QPolygonF({ QPointF( 31, 10 ), QPointF( 31, 31 ), QPointF( 10, 31 ) }));

    return QIcon( pix );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Expand all icon, the counterpart of collapseAllIcon
*
*               The same two boxes with a plus in the front one.
*
* @return       Icon
*/
////////////////////////////////////////////////////////////////////////////////
static QIcon expandAllIcon(void)
{
    QPixmap pix( 36, 36 );
    pix.fill( Qt::transparent );

    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing );
    p.setPen( QPen( GUICOMMON_BRAND_GRAY_DIM, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ));

    // Front box with the plus
    p.drawRoundedRect( QRectF( 5, 5, 21, 21 ), 3, 3 );
    p.drawLine( QPointF( 10.5, 15.5 ), QPointF( 20.5, 15.5 ));
    p.drawLine( QPointF( 15.5, 10.5 ), QPointF( 15.5, 20.5 ));

    // Edges of the box behind it
    p.drawPolyline( QPolygonF({ QPointF( 31, 10 ), QPointF( 31, 31 ), QPointF( 10, 31 ) }));

    return QIcon( pix );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Format numeric value with unit
*
*            	Converts a floating-point value to a localized string and appends
*            	the provided unit (if not empty). Useful for displaying
*            	formatted measurement values in the UI.
*
* @param[in]    v       - Numeric value to format
* @param[in]    unit    - Optional unit suffix (e.g. "°C", "V", "%")
* @return       Formatted value as QString
*/
////////////////////////////////////////////////////////////////////////////////
static inline QString fmtVal(float v, const QString& unit)
{
    // locale-aware, concise; tune precision if you like
    return QString::number(v) + (unit.isEmpty() ? "" : QStringLiteral(" %1").arg(unit));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Convert parameter type to string
*
*            	Returns a human-readable text representation of a parameter type
*            	based on its numeric identifier.
*
* @param[in]    t       - Numeric type identifier
*                         (0 = int, 1 = float, 2 = bool, others = custom)
*
* @return       Type name as QString
*/
////////////////////////////////////////////////////////////////////////////////
static inline QString typeToString(int t)
{
    switch (t) {
        case 0: return QStringLiteral("int");
        case 1: return QStringLiteral("float");
        case 2: return QStringLiteral("bool");
        default: return QStringLiteral("type %1").arg(t);
    }
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PAR_MENU_API
* @{ <!-- BEGIN GROUP -->
*
* 	Following function are part of PAR Menu API.
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	ParMenu Class Constructor
*
* @param[in]	parent - Parent object
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ParMenu::ParMenu(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ParMenu)
{
    ui->setupUi(this);

    // Pop-out button at the end of the toolbar
    m_popOutBtn = createPopOutButton( this );
    ui->parToolbarLayout->addWidget( m_popOutBtn );

    // Toolbar widgets in one container: one row above the table, or a card
    // above the details in tree view (arrangeToolbar)
    parToolbar     = new QWidget( ui->parTableBox );
    parToolbarGrid = new QGridLayout( parToolbar );
    parToolbarGrid->setContentsMargins( 0, 0, 0, 0 );
    parToolbarGrid->setHorizontalSpacing( 12 );
    parToolbarGrid->setVerticalSpacing( 10 );

    // Empty the form's toolbar row: deleting a layout item keeps its widget,
    // the spacer goes (the grid has its own stretch)
    while ( QLayoutItem * item = ui->parToolbarLayout->takeAt( 0 ))
    {
        delete item;
    }
    ui->parTableLayout->insertWidget( 0, parToolbar );

    // Hide groups: the parameters as one list, without groupe bars
    hideGroupsSwitch = new ToggleSwitch( "Hide groups", parToolbar );
    hideGroupsSwitch->setToolTip( "List the parameters without groups, in device order" );

    // Disable all widgets, as COM port is closed
    disableAllWidgets();

    // Set horizontal header labels & style
    ui->parTableWidget->setColumnCount( eParTableNumOf );
    ui->parTableWidget->setHorizontalHeaderLabels({" ID", " Name", " Value", " Unit", " Description" });
    ui->parTableWidget->horizontalHeader()->setDefaultAlignment( Qt::AlignLeft | Qt::AlignVCenter );

    // Connect signal handlers
    connect( ui->parTableWidget,    &QTableWidget::cellClicked,         this, &ParMenu::cellClicked         );
    connect( ui->parTableWidget,    &QTableWidget::cellDoubleClicked,   this, &ParMenu::cellDoubleClicked   );

    // Stretch describtion column
    ui->parTableWidget->horizontalHeader()->setSectionResizeMode( eParTable_Describtion, QHeaderView::Stretch );

    ui->parTableWidget->setWordWrap(true);                           // allow multi-line cells
    ui->parTableWidget->setTextElideMode(Qt::ElideNone);            // don't show "..."

    // Row heights are set by fitRowHeights(), not ResizeToContents: that mode
    // re-measures every row (wrapped text, through the stylesheet) on any cell
    // change, e.g. the colours of a click, which made the table slow
    ui->parTableWidget->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->parTableWidget->verticalHeader()->setDefaultSectionSize(PARMENU_ROW_HEIGHT);
    ui->parTableWidget->verticalHeader()->setVisible(false);       // ID column already numbers rows

    // ID, name, value and unit: the user can resize them, the widths are
    // kept over restarts (saveLayout); the unit fits at least 6 characters
    const QList<int>   widths = { 80, 450, 120, qMax( 80, ParTreeView::unitColumnMinWidth()) };
    const QVariantList saved  = AppSettings::value( AppSettingsKey::ParTableColumns ).toList();

    for ( int col = 0; col < widths.size(); col++ )
    {
        int width = ( saved.size() == widths.size()) ? saved[col].toInt() : widths[col];
        if ( eParTable_Unit == col ) width = qMax( width, ParTreeView::unitColumnMinWidth());

        ui->parTableWidget->horizontalHeader()->setSectionResizeMode( col, QHeaderView::Interactive );
        ui->parTableWidget->setColumnWidth( col, width );
    }
    ui->parTableWidget->horizontalHeaderItem( eParTable_Value)->setTextAlignment( Qt::AlignRight | Qt::AlignVCenter );

    // Do not show grid over table
    ui->parTableWidget->setShowGrid( false );

    // Groupe bars: chevron, hand cursor, roll out/up animation
    ui->parTableWidget->setItemDelegate( new ParMenu_GroupeDelegate( ui->parTableWidget ));
    // Zero minimum lets rows roll up completely in the groupe animation
    ui->parTableWidget->verticalHeader()->setMinimumSectionSize( 0 );

    // Collapse all: small button at the right end of the column titles
    QHeaderView * header = ui->parTableWidget->horizontalHeader();
    collapseAllBtn = new QPushButton( header );
    collapseAllBtn->setIcon( collapseAllIcon());
    collapseAllBtn->setIconSize( QSize( 18, 18 ));
    collapseAllBtn->setFixedSize( 28, 28 );
    collapseAllBtn->setToolTip( "Collapse all groups" );
    collapseAllBtn->setProperty( "tableAction", true );
    connect( collapseAllBtn, &QPushButton::clicked, this, &ParMenu::collapseAllGroupes );

    // Expand all: left of collapse all, same look
    expandAllBtn = new QPushButton( header );
    expandAllBtn->setIcon( expandAllIcon());
    expandAllBtn->setIconSize( QSize( 18, 18 ));
    expandAllBtn->setFixedSize( 28, 28 );
    expandAllBtn->setToolTip( "Expand all groups" );
    expandAllBtn->setProperty( "tableAction", true );
    connect( expandAllBtn, &QPushButton::clicked, this, &ParMenu::expandAllGroupes );

    // Wrapped descriptions change height with the description column width.
    // The description column stretches, so it also resizes with the header.
    connect( header, &QHeaderView::sectionResized, this, [this, header](int logicalIndex)
    {
        if ( eParTable_Describtion != logicalIndex ) return;

        fitRowHeights();
        collapseAllBtn->move( header->width() - collapseAllBtn->width() - 6,
                              ( header->height() - collapseAllBtn->height()) / 2 );
        expandAllBtn->move( collapseAllBtn->x() - expandAllBtn->width() - 2, collapseAllBtn->y());
    });
    ui->parTableWidget->setMouseTracking( true );
    connect( ui->parTableWidget, &QTableWidget::cellEntered, this, [this](int row, int column)
    {
        (void) column;
        const bool clickable = isTableRowParameterGroupe( row ) && ui->parSearch->text().trimmed().isEmpty();
        const Qt::CursorShape shape = clickable ? Qt::PointingHandCursor : Qt::ArrowCursor;

        if ( ui->parTableWidget->viewport()->cursor().shape() != shape )
            ui->parTableWidget->viewport()->setCursor( shape );
    });

    // Search: Ctrl+F anywhere on the page focuses it, Esc in it clears it
    // CTRL requests
    controlTimer = new QTimer( this );
    controlTimer->setSingleShot( true );
    connect( controlTimer, &QTimer::timeout, this, [this]()
    {
        if ( controlPending )
        {
            controlPending = false;
            emit controlRequestFailed( controlId );
        }
        sendNextControl();
    });

    // Every command sent by this page counts as activity
    parCmdActivity.start();
    connect( this, &ParMenu::transmitCommand, this, [this]() { parCmdActivity.restart(); });

    importTimer = new QTimer( this );
    importTimer->setSingleShot( true );
    connect( importTimer, &QTimer::timeout, this, [this]()
    {
        importFailed++;
        sendNextImport();
    });

    searchTimer = new QTimer( this );
    searchTimer->setSingleShot( true );
    searchTimer->setInterval( PARMENU_SEARCH_DELAY_MS );
    connect( searchTimer,   &QTimer::timeout,         this,        &ParMenu::searchChanged );
    connect( ui->parSearch, &QLineEdit::textChanged,  searchTimer, qOverload<>( &QTimer::start ));

    QShortcut * findShortcut = new QShortcut( QKeySequence::Find, this );
    findShortcut->setContext( Qt::WidgetWithChildrenShortcut );
    connect( findShortcut, &QShortcut::activated, this, [this]()
    {
        ui->parSearch->setFocus();
        ui->parSearch->selectAll();
    });

    QShortcut * clearShortcut = new QShortcut( QKeySequence( Qt::Key_Escape ), ui->parSearch );
    clearShortcut->setContext( Qt::WidgetShortcut );
    connect( clearShortcut, &QShortcut::activated, ui->parSearch, &QLineEdit::clear );

    groupeAnim = new QVariantAnimation( this );
    groupeAnim->setDuration( PARMENU_GROUPE_ANIM_MS );
    groupeAnim->setEasingCurve( QEasingCurve::InOutCubic );
    connect( groupeAnim, &QVariantAnimation::valueChanged, this, &ParMenu::groupeAnimStep );
    connect( groupeAnim, &QVariantAnimation::finished,     this, &ParMenu::groupeAnimEnd  );

    // Disable selection
    ui->parTableWidget->setSelectionMode(QAbstractItemView::NoSelection);

    // Create timers
    readAllBtn_timer = new QTimer(parent);
    readAllBtn_timer->setSingleShot( true );

    storeAllBtn_timer = new QTimer(parent);
    storeAllBtn_timer->setSingleShot( true );

    readWritePar_timer = new QTimer(parent);
    readWritePar_timer->setSingleShot( true );

    // Connect to timeout callback & start
    connect( readAllBtn_timer, &QTimer::timeout, this, &ParMenu::readAllBtnTimerExpire    );
    connect( storeAllBtn_timer, &QTimer::timeout, this, &ParMenu::storeAllBtnTimerExpire    );
    connect( readWritePar_timer, &QTimer::timeout, this, &ParMenu::readWriteParTimerExpire    );

    ui->parWriteValue->hide();

    // Setup context menu
    ui->parTableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->parTableWidget, &QTableWidget::customContextMenuRequested, this, &ParMenu::showContextMenu);

    // Copy shortcut only takes parameter value not anything else
    QShortcut* copyShortcut = new QShortcut(QKeySequence::Copy, ui->parTableWidget);
    connect(copyShortcut, &QShortcut::activated, this, [this]() {
        QTableWidgetItem* current = ui->parTableWidget->currentItem();
        if (!current) return;

        int row = current->row();
        // Always grab the item in eParTable_Value column
        QTableWidgetItem* valueItem = ui->parTableWidget->item(row, eParTable_Value);
        if (valueItem) {
            QClipboard* clipboard = QGuiApplication::clipboard();
            clipboard->setText(valueItem->text());
        }
    });

    // Writes that wait for another PAR command
    writeQueueTimer = new QTimer( this );
    writeQueueTimer->setSingleShot( true );
    connect( writeQueueTimer, &QTimer::timeout, this, &ParMenu::sendQueuedWrite );

    // Numbers only in the value field, pattern per parameter (cellClicked)
    parWriteValidator = new QRegularExpressionValidator( ui->parWriteValue );
    ui->parWriteValue->setValidator( parWriteValidator );
    parWriteAlign    = ui->parWriteValue->alignment();
    parWriteMaxWidth = ui->parWriteValue->maximumWidth();

    // Tree view below the toolbar card, instead of the table and its detail
    // card: its own tree and detail cards
    parTree = new ParTreeView( this );
    parTree->setCollapseAllIcons( collapseAllIcon(), expandAllIcon());
    parTree->setPortOpen( portOpen );
    parTree->hide();
    ui->parPageLayout->insertWidget( ui->parPageLayout->indexOf( ui->parTableBox ) + 1, parTree );

    connect( parTree, &ParTreeView::selected,       this, [this](const QString &parId) { selectedParId = parId; });
    connect( parTree, &ParTreeView::writeRequested, this, &ParMenu::writeParameter );
    connect( parTree, &ParTreeView::readRequested,  this, &ParMenu::readParameter );
    connect( parTree, &ParTreeView::collapseAllRequested, this, &ParMenu::collapseAllGroupes );
    connect( parTree, &ParTreeView::expandAllRequested,   this, &ParMenu::expandAllGroupes );
    connect( parTree, &ParTreeView::contextMenuRequested, this, &ParMenu::execParameterMenu );
    connect( parTree, &ParTreeView::controlRequested,     this, &ParMenu::showControlMenu );
    connect( parTree, &ParTreeView::groupeToggled, this, [this](const QString &groupe, const bool collapsed)
    {
        if ( collapsed ) collapsedGroupes.insert( groupe );
        else             collapsedGroupes.remove( groupe );
    });
    connect( parTree, &ParTreeView::watchRequested, this, [this](const QString &parId)
    {
        Parameter * par = (Parameter*) getParameterById( parId );
        if ( nullptr != par ) emit addToWatch( par );
    });

    // Table until MainWindow applies the Settings page choice
    setTreeView( false );

    // Show only changed and Hide groups of the last session
    AppSettings::bindSwitch( ui->showOnlyChanged, AppSettingsKey::ParOnlyChanged );
    AppSettings::bindSwitch( hideGroupsSwitch,    AppSettingsKey::ParHideGroups );
    connect( hideGroupsSwitch, &ToggleSwitch::toggled, this, [this]() { showParameters(); });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Arrange the toolbar for the table or the tree view
*
*               Table: one row, search on the left, buttons on the right.
*               Tree (half width, above the details): Read All, Store All and
*               pop-out; Export, Import and Show only changed; the search
*               below them, full width.
*
* @param[in]    tree    - Tree view
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::arrangeToolbar(const bool tree)
{
    QGridLayout * g = parToolbarGrid;

    while ( QLayoutItem * item = g->takeAt( 0 ))
    {
        delete item;
    }
    for ( int col = 0; col < 9; col++ ) g->setColumnStretch( col, 0 );

    // Tree: the two switches stacked at the right edge, text first, so the
    // switches and the text ends line up; table: switch first, as everywhere
    ui->showOnlyChanged->setSwitchOnRight( tree );
    hideGroupsSwitch->setSwitchOnRight( tree );

    if ( tree )
    {
        g->addWidget( ui->readAllParBtn,   0, 0 );
        g->addWidget( ui->storeAllParBtn,  0, 1 );
        g->addWidget( m_popOutBtn,         0, 3, Qt::AlignRight );
        g->addWidget( ui->exportParBtn,    1, 0 );
        g->addWidget( ui->importParBtn,    1, 1 );
        g->addWidget( ui->showOnlyChanged, 1, 2, 1, 2, Qt::AlignRight );
        g->addWidget( hideGroupsSwitch,    2, 2, 1, 2, Qt::AlignRight );
        g->addWidget( ui->parSearch,       3, 0, 1, 4 );
        g->setColumnStretch( 2, 1 );
    }
    else
    {
        g->addWidget( ui->parSearch,       0, 0 );
        g->addWidget( ui->showOnlyChanged, 0, 2 );
        g->addWidget( hideGroupsSwitch,    0, 3 );
        g->addWidget( ui->exportParBtn,    0, 4 );
        g->addWidget( ui->importParBtn,    0, 5 );
        g->addWidget( ui->readAllParBtn,   0, 6 );
        g->addWidget( ui->storeAllParBtn,  0, 7 );
        g->addWidget( m_popOutBtn,         0, 8 );
        g->setColumnStretch( 1, 1 );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Save column widths of table and tree (on app close)
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::saveLayout(void)
{
    QVariantList widths;

    for ( int col = eParTable_Id; col <= eParTable_Unit; col++ )
    {
        widths.append( ui->parTableWidget->columnWidth( col ));
    }

    AppSettings::setValue( AppSettingsKey::ParTableColumns, widths );
    parTree->saveLayout();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	ParMenu Class Desctructor
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ParMenu::~ParMenu()
{
    delete ui;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Get number of all parameters
*
* @return       Number of device parameters
*/
////////////////////////////////////////////////////////////////////////////////
int ParMenu::getNumberOfParams() const
{
    return params.count();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Get parameter from table
*
* @param[in]    row - Parameter table row
* @return       If OK, parameter, else NULL pointer
*/
////////////////////////////////////////////////////////////////////////////////
const Parameter *ParMenu::getParameterFromTable(const int row) const
{
    // Get parameter ID
    const QString parId = getTableItem( ui->parTableWidget, row, eParTable_Id )->text();

    return getParameterById( parId );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Get parameter ID from table
*
* @param[in]    row - Parameter table row
* @return       parameter ID
*/
////////////////////////////////////////////////////////////////////////////////
const QString ParMenu::getParameterIdFromTable(const int row) const
{
    const Parameter * par = getParameterFromTable(row);

    if ( nullptr == par ) return QString();

    return par->getId();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Get parameter ID from table
*
* @param[in]    parId - Parameter ID
* @return       Parameter or nullptr if parameter doesn't exsist
*/
////////////////////////////////////////////////////////////////////////////////
const Parameter *ParMenu::getParameterById(const QString &parId) const
{
    // This row is not a parameter, might be parameter groupe
    if ( parId.isEmpty()) return nullptr;

    for (const Parameter &par: std::as_const(params))
    {
        if ( par.getId() == parId )
        {
            return &par;
        }
    }

    return nullptr;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Clear complete parameter table
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::clearTable(void)
{
    // Running groupe animation refers to rows about to be removed
    groupeAnim->stop();
    groupeAnimEnd();

    // Reset row count
    ui->parTableWidget->setRowCount(0);
    ui->parTableWidget->clearContents();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Append parameter to table
*
* @param[in]    par - Parameter
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::appendParameterToTable(const Parameter & par)
{
    // Get number of rows
    const int row = ui->parTableWidget->rowCount();
    ui->parTableWidget->insertRow( row );

    // Assemble column details
    const QString value = par.formatText( displayFormat.value( par.getId(), ePARAMETER_FORMAT_DEC ));
    const QVector<QString> col_desc = { par.getId(), par.getName(), value, par.getUnit(), par.getDescribtion(), "" };

    // Create and set items to table
    for ( int col = 0; col < eParTableNumOf; col++)
    {
        // Create new items for table
        QTableWidgetItem * item = new QTableWidgetItem( col_desc[col] );

        // Set flags
        item->setFlags( Qt::ItemIsEnabled );

        // Align paramter value to right
        if ( col == eParTable_Value )
        {
            item->setTextAlignment( Qt::AlignRight | Qt::AlignVCenter );
        }
        else
        {
            item->setTextAlignment( Qt::AlignLeft | Qt::AlignVCenter );
        }

        // Put created items to table
        ui->parTableWidget->setItem( row, col, item );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Append parameter groupe bar to table
*
* @param[in]    groupe  - Groupe node (name, key, level)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::appendGroupeToTable(const ParameterGroupe &groupe)
{
    // Get number of rows
    const int row = ui->parTableWidget->rowCount();
    ui->parTableWidget->insertRow( row );
    const QVector<QString> col_desc = { "", groupe.name, "", "", "", "", "" };

    // Create and set items to table
    for ( int col = 0; col < eParTableNumOf; col++)
    {
        // Create new items for table
        QTableWidgetItem * item = new QTableWidgetItem( col_desc[col] );

        // Set flags
        item->setFlags( Qt::ItemIsEnabled );
        item->setTextAlignment( Qt::AlignLeft | Qt::AlignVCenter );
        item->setToolTip( "Click to collapse or expand" );
        item->setSizeHint( QSize( 0, GuiCommonGroupeHeight( groupe.level )));

        // Put created items to table
        ui->parTableWidget->setItem( row, col, item );
    }

    // Full path: two subgroupes may have the same name under different parents
    ui->parTableWidget->item( row, eParTable_Name )->setData( PARMENU_GROUPE_KEY_ROLE,   groupe.key );
    ui->parTableWidget->item( row, eParTable_Name )->setData( PARMENU_GROUPE_LEVEL_ROLE, groupe.level );
    ui->parTableWidget->item( row, eParTable_Id   )->setData( PARMENU_RAIL_ROLE,         groupe.level );

    // Chevron drawn by ParMenu_GroupeDelegate, expansion set by applyCollapsedGroupes()
    ui->parTableWidget->item( row, eParTable_Describtion )->setData( PARMENU_GROUPE_ROLE, 1.0 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Display complete parameter table
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::showTable()
{
    buildTable( false );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Display only changed parameter table
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::showTableOnlyChanged(void)
{
    buildTable( true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Build the table from the groupe tree
*
*               Each groupe bar (subgroupes after the rows of their parent),
*               then its own parameters. Groupes without a shown parameter
*               below them are left out.
*
* @param[in]    onlyChanged - Only RW parameters with a non-default value
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::buildTable(const bool onlyChanged)
{
    QVector<Parameter> shown;

    for ( const Parameter &par : std::as_const( params ))
    {
        if ( !onlyChanged || ( par.isChanged() && par.getAccess()))
        {
            shown.append( par );
        }
    }

    const QVector<ParameterGroupe> groupes = ParameterGroupes::build( shown );

    // Clear table
    clearTable();
    ui->parTableWidget->setUpdatesEnabled( false );

    // Hide groups: the parameters in device order, no groupe bars
    if ( hideGroupsSwitch->isChecked())
    {
        for ( const Parameter &par : std::as_const( shown ))
        {
            appendParameterToTable( par );
        }
    }

    for ( const int node : hideGroupsSwitch->isChecked() ? QList<int>() : ParameterGroupes::order( groupes ))
    {
        appendGroupeToTable( groupes[node] );

        for ( const int i : groupes[node].rows )
        {
            appendParameterToTable( shown[i] );

            // Rails of the subgroupes the parameter is in
            const int row = ui->parTableWidget->rowCount() - 1;
            ui->parTableWidget->item( row, eParTable_Id )->setData( PARMENU_RAIL_ROLE, groupes[node].level );
        }
    }

    applyCollapsedGroupes();
    fitRowHeights();

    // Repaint
    repaintTable();
    ui->parTableWidget->setUpdatesEnabled( true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Repaint complete table
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::repaintTable()
{
    const QTableWidget * table = ui->parTableWidget;

    // Parameters by ID, avoids a linear search per row
    QHash<QString, const Parameter *> byId;
    byId.reserve( params.size());
    for ( const Parameter &par : std::as_const( params ))
    {
        byId.insert( par.getId(), &par );
    }

    // Stripes restart at each groupe, so its first parameter is always dark
    bool odd = false;

    for (uint32_t row_it = 0U; row_it < table->rowCount(); row_it++)
    {
        // Get item from first column
        const QTableWidgetItem * item = table->item(row_it, 0);

        // Is parameter group
        if ( item->text() == "" )
        {
            // Level by brightness: Gray, then two darker steps; level 3 not bold
            const int level = groupeLevelOfRow( row_it );
            setTableRowBg( row_it, GuiCommonGroupeColor( level ));
            setTableRowFg( row_it, QColor( 0xff, 0xff, 0xff ));
            setTableRowFont( row_it, ( level >= 3 ) ? GUICOMMON_TABLE_FONT_NORMAL : GUICOMMON_TABLE_FONT_SEL );
            odd = false;
        }
        else
        {
            // Odd row background color
            if ( odd )
            {
                setTableRowBg( row_it, GUICOMMON_TABLE_BG_ODD );
            }

            // Even row background color
            else
            {
                setTableRowBg( row_it, GUICOMMON_TABLE_BG_EVEN );
            }

            // Rows filtered out by search do not break the stripes
            const QVariant match = item->data( PARMENU_MATCH_ROLE );
            if ( !match.isValid() || match.toBool())
            {
                odd = !odd;
            }

            // Set foreground color and font; ID and unit dim
            setTableRowFg( row_it, GUICOMMON_TABLE_FG_NORMAL );
            setTableRowFont( row_it, GUICOMMON_TABLE_FONT_NORMAL );
            setTableItemFg( row_it, eParTable_Id,   GUICOMMON_BRAND_GRAY_DIM );
            setTableItemFg( row_it, eParTable_Unit, GUICOMMON_BRAND_GRAY_DIM );
            table->item( row_it, eParTable_Id )->setData( PARMENU_CURRENT_ROLE, false );

            // Values white, RW bold, read-only not bold; non-default RW
            // values accent light
            const Parameter * par = byId.value( item->text(), nullptr );
            if ( nullptr != par )
            {
                const bool rw = par->getAccess();

                setTableItemFont( row_it, eParTable_Value, rw ? GUICOMMON_TABLE_FONT_SEL : GUICOMMON_TABLE_FONT_NORMAL );

                if ( rw && par->isValid() && par->isChanged())
                    setTableItemFg( row_it, eParTable_Value, GUICOMMON_TABLE_FG_CHANGED );
            }
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Set backgorund color in parameter table for item
*
* @param[in]    row     - Row in table
* @param[in]    col     - Column in table
* @param[in]    color   - Color of row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setTableItemBg(const int row, const int col, const QColor color)
{
    QTableWidgetItem* it = getTableItem(ui->parTableWidget, row, col);

    if ( nullptr != it )
    {
        it->setBackground( QBrush( color ));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Set backgorund color in parameter table for complete given row
*
* @param[in]    row     - Row in table
* @param[in]    color   - Color of row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setTableRowBg(const int row, const QColor color)
{
    for (int col = 0; col < eParTableNumOf; col++)
    {
        setTableItemBg( row, col, color );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Set foreground color in parameter table for item
*
* @param[in]    row     - Row in table
* @param[in]    col     - Column in table
* @param[in]    color   - Color of row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setTableItemFg(const int row, const int col, const QColor color)
{
    QTableWidgetItem* it = getTableItem(ui->parTableWidget, row, col);

    if ( nullptr != it )
    {
        it->setForeground( QBrush( color ));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Set foreground color in parameter table for complete given row
*
* @param[in]    row     - Row in table
* @param[in]    color   - Color of row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setTableRowFg(const int row, const QColor color)
{
    for (int col = 0; col < eParTableNumOf; col++)
    {
        setTableItemFg( row, col, color );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Set font in parameter table for given item
*
* @param[in]    row     - Row in table
* @param[in]    col     - Column in table
* @param[in]    font    - Font
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setTableItemFont(const int row, const int col, const QFont font)
{
    QTableWidgetItem* it = getTableItem(ui->parTableWidget, row, col);

    if ( nullptr != it )
    {
        it->setFont( font );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Set font in parameter table for complete given row
*
* @param[in]    row     - Row in table
* @param[in]    font    - Font
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setTableRowFont(const int row, const QFont font)
{
    for (int col = 0; col < eParTableNumOf; col++)
    {
        setTableItemFont( row, col, font );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Paint selected row in parameter table
*
* @param[in]    row     - Selected row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::paintSelectedRow(const int row)
{
    QTableWidget * table = ui->parTableWidget;
    if (( row < 0 ) || ( row >= table->rowCount()) || ( nullptr == table->item( row, eParTable_Id ))) return;

    // accent dark with an accent edge (delegate), white text (also a changed
    // value: accent light is too weak on accent dark), ID and unit lighter than
    // dim; RW values stay bold
    const Parameter * par = getParameterById( table->item( row, eParTable_Id )->text());
    const bool        rw  = ( nullptr != par ) && par->getAccess();

    setTableRowBg( row, GUICOMMON_TABLE_BG_CURRENT );
    setTableRowFg( row, GUICOMMON_TABLE_FG_SEL );
    setTableRowFont( row, GUICOMMON_TABLE_FONT_NORMAL );
    setTableItemFg( row, eParTable_Id,   GUICOMMON_TABLE_FG_CURRENT_DIM );
    setTableItemFg( row, eParTable_Unit, GUICOMMON_TABLE_FG_CURRENT_DIM );
    setTableItemFont( row, eParTable_Value, rw ? GUICOMMON_TABLE_FONT_SEL : GUICOMMON_TABLE_FONT_NORMAL );

    table->item( row, eParTable_Id )->setData( PARMENU_CURRENT_ROLE, true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Check if given row is parameter groupe
*
* @param[in]    row     - Selected row
* @return       true if parameter group
*/
////////////////////////////////////////////////////////////////////////////////
bool ParMenu::isTableRowParameterGroupe(const int row) const
{
    // Get current row details
    const QTableWidgetItem * id_item = getTableItem( ui->parTableWidget, row, eParTable_Id );

    if ( nullptr != id_item )
    {
        const QString parID = id_item->text();
        return parID.isEmpty();
    }

    return false;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Check if given row is parameter
*
* @param[in]    row     - Selected row
* @return       true if parameter
*/
////////////////////////////////////////////////////////////////////////////////
bool ParMenu::isTableRowParameter(const int row) const
{
    // If not parameter groupe than its parameter :)
    return ( false == isTableRowParameterGroupe(row));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Collapse or expand parameter groupe
*
* @param[in]    row     - Groupe row in table
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::toggleGroupe(const int row)
{
    // While searching all matching groupes stay expanded
    if ( !ui->parSearch->text().trimmed().isEmpty()) return;

    if ( nullptr == getTableItem( ui->parTableWidget, row, eParTable_Name )) return;

    const QString groupe   = groupeKeyOfRow( row );
    const bool    collapse = !collapsedGroupes.contains( groupe );

    if ( collapse )
    {
        collapsedGroupes.insert( groupe );

        // Closing a groupe closes its subgroupes too, so they open closed
        const int level = groupeLevelOfRow( row );
        for ( int r = row + 1; ( r < ui->parTableWidget->rowCount())
                            && ( isTableRowParameter( r ) || ( groupeLevelOfRow( r ) > level )); r++ )
        {
            if ( isTableRowParameterGroupe( r )) collapsedGroupes.insert( groupeKeyOfRow( r ));
        }
    }
    else
    {
        collapsedGroupes.remove( groupe );
    }

    // Previous animation jumps to its end
    groupeAnim->stop();
    groupeAnimEnd();

    animateGroupe( row, collapse );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Collapse every parameter groupe at once, without animation
*
*               The selected parameter is deselected, so no groupe stays
*               open for it.
*
* @note         While searching, matching groupes stay expanded until the
*               search is cleared.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::collapseAllGroupes(void)
{
    for ( const QString &key : ParameterGroupes::keys( params ))
    {
        collapsedGroupes.insert( key );
    }

    clearSelection();
    applyAllGroupes();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Expand every parameter groupe at once, without animation
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::expandAllGroupes(void)
{
    collapsedGroupes.clear();
    applyAllGroupes();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Deselect the selected parameter in table and tree
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::clearSelection(void)
{
    selectedParId.clear();

    repaintTable();
    ui->parInfo->clear();
    ui->parWriteInfo->clear();
    ui->parWriteUnit->clear();
    ui->parWriteValue->hide();
    ui->parWriteValue->clear();

    if ( nullptr != parTree ) parTree->select( QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Show collapsedGroupes in table and tree after a change of all groupes
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::applyAllGroupes(void)
{
    QTableWidget * table = ui->parTableWidget;

    groupeAnim->stop();
    groupeAnimEnd();

    // Rows change in bulk: one repaint at the end
    table->setUpdatesEnabled( false );
    applyCollapsedGroupes();
    table->setUpdatesEnabled( true );

    if ( nullptr != parTree ) parTree->applyFilter( ui->parSearch->text().trimmed(), collapsedGroupes );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Start rolling groupe parameters up (collapse) or down (expand)
*
*               Takes the whole groupe below the bar, subgroupes included.
*               Expanding shows only rows that are visible afterwards, e.g.
*               not those of a collapsed subgroupe.
*
* @param[in]    row         - Groupe row in table
* @param[in]    collapse    - true to collapse, false to expand
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::animateGroupe(const int row, const bool collapse)
{
    QTableWidget * table = ui->parTableWidget;
    const int      level = groupeLevelOfRow( row );
    const QVector<bool> hidden = tableRowsHidden( nullptr );

    groupeAnimRow      = row;
    groupeAnimCollapse = collapse;

    for ( int r = row + 1; ( r < table->rowCount())
                        && ( isTableRowParameter( r ) || ( groupeLevelOfRow( r ) > level )); r++ )
    {
        if ( collapse )
        {
            if ( table->isRowHidden( r )) continue;

            groupeAnimRows.append( r );
            groupeAnimHeights.append( table->rowHeight( r ));
        }
        else
        {
            if ( hidden[r] ) continue;

            table->setRowHidden( r, false );
            groupeAnimRows.append( r );
            groupeAnimHeights.append( rowHeightFor( r ));
        }
    }

    // First frame before the table repaints
    groupeAnimStep( collapse ? 1.0 : 0.0 );

    groupeAnim->setStartValue( collapse ? 1.0 : 0.0 );
    groupeAnim->setEndValue(   collapse ? 0.0 : 1.0 );
    groupeAnim->start();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Groupe animation frame
*
*               Rows fill one after another, so the groupe rolls out like a
*               curtain instead of every row shrinking at once.
*
* @param[in]    value   - Expansion, 0.0 collapsed .. 1.0 expanded
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::groupeAnimStep(const QVariant &value)
{
    if ( groupeAnimRow < 0 ) return;

    QTableWidget * table = ui->parTableWidget;
    const qreal expansion = value.toReal();

    int total = 0;
    for ( const int h : std::as_const( groupeAnimHeights ))
    {
        total += h;
    }

    int shown = qRound( total * expansion );

    for ( int i = 0; i < groupeAnimRows.size(); i++ )
    {
        const int h = qBound( 0, shown, groupeAnimHeights[i] );
        table->setRowHeight( groupeAnimRows[i], h );
        shown -= h;
    }

    table->item( groupeAnimRow, eParTable_Describtion )->setData( PARMENU_GROUPE_ROLE, expansion );

    // The table repaints only part of the viewport after row resizes, which
    // left stale rows on screen when a groupe was toggled again mid-animation
    table->viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Put groupe animation into its end state
*
*               Animated rows get their full height back (a row hidden at
*               height 0 stayed 0 when it was shown again), then the groupe
*               state decides which rows are hidden.
*
* @note         Also called when an animation is interrupted.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::groupeAnimEnd(void)
{
    if ( groupeAnimRow < 0 ) return;

    QTableWidget * table = ui->parTableWidget;

    for ( int i = 0; i < groupeAnimRows.size(); i++ )
    {
        table->setRowHeight( groupeAnimRows[i], groupeAnimHeights[i] );
    }

    groupeAnimRow = -1;
    groupeAnimRows.clear();
    groupeAnimHeights.clear();

    applyCollapsedGroupes();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Which table rows are hidden by collapsed groupes and search
*
*               A row is hidden under a collapsed (or hidden) groupe at any
*               level above it. While searching, only matching parameters
*               and the groupes above them are shown, all expanded.
*
* @param[out]   match   - Per row: parameter matches the search (optional)
* @return       Per row: hidden
*/
////////////////////////////////////////////////////////////////////////////////
QVector<bool> ParMenu::tableRowsHidden(QVector<bool> *match) const
{
    const QTableWidget * table = ui->parTableWidget;
    const int            rows  = table->rowCount();
    const QString        text  = ui->parSearch->text().trimmed();
    const bool           searching = !text.isEmpty();

    QVector<bool> hidden( rows, false );
    QVector<bool> matches( rows, false );
    QVector<bool> subMatch( rows, false );

    // Parameter rows match by their own groupe key (the full path)
    QString key;
    for ( int row = 0; row < rows; row++ )
    {
        if ( isTableRowParameterGroupe( row )) key = groupeKeyOfRow( row );
        else
        {
            const Parameter * par = getParameterFromTable( row );
            matches[row] = matchesSearch( row, ( nullptr != par ) ? par->getGroupe() : key, text );
        }
    }

    // A groupe has a match when a parameter anywhere below it matches
    for ( int row = 0; row < rows; row++ )
    {
        if ( !isTableRowParameterGroupe( row )) continue;

        const int level = groupeLevelOfRow( row );

        for ( int r = row + 1; ( r < rows ) && ( isTableRowParameter( r ) || ( groupeLevelOfRow( r ) > level )); r++ )
        {
            if ( isTableRowParameter( r ) && matches[r] )
            {
                subMatch[row] = true;
                break;
            }
        }
    }

    // Open groupes above the row: (level, everything below it is hidden)
    QList<QPair<int, bool>> stack;

    for ( int row = 0; row < rows; row++ )
    {
        if ( isTableRowParameterGroupe( row ))
        {
            const int level = groupeLevelOfRow( row );
            while ( !stack.isEmpty() && ( stack.last().first >= level )) stack.removeLast();

            const bool above     = !stack.isEmpty() && stack.last().second;
            const bool collapsed = !searching && collapsedGroupes.contains( groupeKeyOfRow( row ));

            hidden[row] = above || ( searching && !subMatch[row] );
            stack.append( qMakePair( level, above || collapsed || hidden[row] ));
        }
        else
        {
            hidden[row] = ( !stack.isEmpty() && stack.last().second ) || !matches[row];
        }
    }

    if ( nullptr != match ) *match = matches;

    return hidden;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Hide rows of collapsed groupes and set groupe chevrons
*
*               While searching, only matching parameters are shown, groupes
*               without a match are hidden and the rest are shown expanded.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::applyCollapsedGroupes(void)
{
    QTableWidget * table = ui->parTableWidget;
    const bool     searching = !ui->parSearch->text().trimmed().isEmpty();

    QVector<bool>       match;
    const QVector<bool> hidden = tableRowsHidden( &match );

    for ( int row = 0; row < table->rowCount(); row++ )
    {
        if ( isTableRowParameterGroupe( row ))
        {
            const bool collapsed = !searching && collapsedGroupes.contains( groupeKeyOfRow( row ));
            table->item( row, eParTable_Describtion )->setData( PARMENU_GROUPE_ROLE, collapsed ? 0.0 : 1.0 );
        }
        else
        {
            table->item( row, eParTable_Id )->setData( PARMENU_MATCH_ROLE, match[row] );
        }

        // Only rows that change are touched, each setRowHidden() relayouts the table
        if ( table->isRowHidden( row ) != hidden[row] )
        {
            table->setRowHidden( row, hidden[row] );
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Groupe key (full path) of a groupe row
*
* @param[in]    row     - Groupe row in table
* @return       Key, empty for the root groupe or a parameter row
*/
////////////////////////////////////////////////////////////////////////////////
QString ParMenu::groupeKeyOfRow(const int row) const
{
    const QTableWidgetItem * item = getTableItem( ui->parTableWidget, row, eParTable_Name );

    return ( nullptr == item ) ? QString() : item->data( PARMENU_GROUPE_KEY_ROLE ).toString();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Groupe level of a groupe row
*
* @param[in]    row     - Groupe row in table
* @return       Level 1..3, 0 for a parameter row
*/
////////////////////////////////////////////////////////////////////////////////
int ParMenu::groupeLevelOfRow(const int row) const
{
    const QTableWidgetItem * item = getTableItem( ui->parTableWidget, row, eParTable_Name );

    return ( nullptr == item ) ? 0 : item->data( PARMENU_GROUPE_LEVEL_ROLE ).toInt();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Height of a table row
*
*               Groupe bars have a fixed height. A parameter row is at least
*               PARMENU_ROW_HEIGHT and grows when its name or description
*               wraps. Measured with font metrics only, which is cheap.
*
* @param[in]    row     - Row in table
* @return       Row height in px
*/
////////////////////////////////////////////////////////////////////////////////
int ParMenu::rowHeightFor(const int row) const
{
    if ( isTableRowParameterGroupe( row )) return GuiCommonGroupeHeight( groupeLevelOfRow( row ));

    const QTableWidget * table = ui->parTableWidget;
    const QFontMetrics   fm( GUICOMMON_TABLE_FONT_NORMAL );
    int height = PARMENU_ROW_HEIGHT;

    for ( const int col : { eParTable_Name, eParTable_Describtion })
    {
        const QTableWidgetItem * item = table->item( row, col );
        if ( nullptr == item || item->text().isEmpty()) continue;

        // Cell text margins of the item view
        const int width = table->columnWidth( col ) - 8;
        if ( width <= 0 ) continue;

        const QRect text = fm.boundingRect( QRect( 0, 0, width, 100000 ), Qt::TextWordWrap, item->text());
        height = qMax( height, text.height() + 8 );
    }

    return height;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Set the height of every table row (see rowHeightFor)
*
* @note         Called when the table is built and when the description
*               column width changes, not on cell changes.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::fitRowHeights(void)
{
    // Animated rows get their height from the animation
    if ( groupeAnimRow >= 0 ) return;

    QTableWidget * table = ui->parTableWidget;

    for ( int row = 0; row < table->rowCount(); row++ )
    {
        const int height = rowHeightFor( row );

        if ( table->rowHeight( row ) != height )
            table->setRowHeight( row, height );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Check if parameter row matches search text
*
*               Search text is matched (case insensitive) against parameter
*               ID, name, description and groupe name.
*
* @param[in]    row     - Parameter row in table
* @param[in]    groupe  - Name of the row's parameter groupe
* @param[in]    text    - Search text, trimmed
* @return       true if it matches or search text is empty
*/
////////////////////////////////////////////////////////////////////////////////
bool ParMenu::matchesSearch(const int row, const QString &groupe, const QString &text) const
{
    if ( text.isEmpty()) return true;

    if ( groupe.contains( text, Qt::CaseInsensitive )) return true;

    for ( const int col : { eParTable_Id, eParTable_Name, eParTable_Describtion })
    {
        const QTableWidgetItem * item = getTableItem( ui->parTableWidget, row, col );

        if (( nullptr != item ) && item->text().contains( text, Qt::CaseInsensitive ))
        {
            return true;
        }
    }

    return false;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Search text changed
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::searchChanged(void)
{
    QTableWidget * table = ui->parTableWidget;

    // Running groupe animation would unhide filtered rows
    groupeAnim->stop();
    groupeAnimEnd();

    // Rows change in bulk: one repaint at the end
    table->setUpdatesEnabled( false );

    applyCollapsedGroupes();
    repaintTable();

    table->setUpdatesEnabled( true );

    if ( treeView ) parTree->applyFilter( ui->parSearch->text().trimmed(), collapsedGroupes );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	"readAllBtn_timer" timer expire callback
*
*           On "Read All" button press, command gets send to end-device and
*           based on the answer button color gets changed for a specific amount
*           of time. After that time pass, this callback is triggered to clear
*           button background color.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::readAllBtnTimerExpire()
{
    resetPushButtonBgColor( ui->readAllParBtn );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	"storeAllBtn_timer" timer expire callback
*
*           On "Store All" button press, command gets send to end-device and
*           based on the answer button color gets changed for a specific amount
*           of time. After that time pass, this callback is triggered to clear
*           button background color.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::storeAllBtnTimerExpire()
{
    resetPushButtonBgColor( ui->storeAllParBtn );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	"readWritePar_timer" timer expire callback
*
*           On double mouse click on parameter table, parameter gets read and
*           it shows status of read by changing background color. Here that
*           color gets restored to original.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::readWriteParTimerExpire()
{
    // Repaint
    repaintTable();
    parTree->clearFlash();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Single mose click on table cell slot
*
* @param[in]    row     - Clicked row
* @param[in]    column  - CLicked column
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::cellClicked(int row, int column)
{
    // Unused
    (void) column;

    // Paint selected row, ignore parameter groupe
    if ( isTableRowParameter( row ))
    {
        repaintTable();
        paintSelectedRow( row );

        // Show parameter info
        const QString rowId = getParameterIdFromTable( row );
        selectedParId = rowId;
        for (Parameter &par : params)
        {
            if ( rowId == par.getId())
            {
                updateParamInfoLabel(par);

                // Parameter has RW access
                if ( par.getAccess())
                {
                    ui->parWriteInfo->setText( "Set <b>" + par.getName() + "</b> value");
                    ui->parWriteUnit->setText( par.getUnit());
                    parWriteValidator->setRegularExpression( QRegularExpression( par.editorPattern()));
                    ui->parWriteValue->show();
                    ui->parWriteValue->clear();

                    // A string or byte array starts from its value, to be edited
                    // (wider, left aligned); numbers keep the field of the form
                    if ( !par.isNumeric())
                    {
                        ui->parWriteValue->setText( par.displayText());
                        ui->parWriteValue->setCursorPosition( 0 );
                        ui->parWriteValue->setAlignment( Qt::AlignLeft | Qt::AlignVCenter );
                        ui->parWriteValue->setMaximumWidth( QWIDGETSIZE_MAX );
                    }
                    else
                    {
                        ui->parWriteValue->setAlignment( parWriteAlign );
                        ui->parWriteValue->setMaximumWidth( parWriteMaxWidth );
                    }
                }
                else
                {
                    ui->parWriteInfo->clear();
                    ui->parWriteUnit->clear();
                    ui->parWriteValue->hide();
                    ui->parWriteValue->clear();
                }

                break;
            }
        }
    }
    else
    {
        toggleGroupe( row );

        selectedParId.clear();
        ui->parInfo->clear();
        ui->parWriteInfo->clear();
        ui->parWriteUnit->clear();
        ui->parWriteValue->hide();
        ui->parWriteValue->clear();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Double click on Com table cell signal handler
*
* @param[in]    row     - Clicked row
* @param[in]    column  - CLicked column
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::cellDoubleClicked(int row, int column)
{
    // Unused
    (void) column;

    // Read parameter value from device
    if ( isTableRowParameter( row ))
    {
        // Parameters of the last read stay shown while the port is closed
        if ( !portOpen ) return;

        readParameter( getParameterIdFromTable( row ));

        for (Parameter &par : params)
        {
            if ( getParameterIdFromTable( row ) == par.getId())
            {
                // Parameter has RW access
                if ( par.getAccess())
                {
                    ui->parWriteValue->setFocus();
                }

                break;
            }
        }
    }

    // A second click on a groupe within the double-click time arrives here
    // instead of cellClicked, it toggles the groupe back
    else
    {
        toggleGroupe( row );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Update parameter information details
*
* @param[in]    p - Parameter
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::updateParamInfoLabel(const Parameter& p)
{
    // Rich text collapses plain spaces, so the gaps are non-breaking
    const QString bullet = QStringLiteral("&nbsp;&nbsp;&nbsp;&middot;&nbsp;&nbsp;&nbsp;");

    // "name value" pairs, dimmed name and bold value
    auto field = [](const QString &name, const QString &value)
    {
        return QStringLiteral("<span style='color:%1'>%2</span>&nbsp;&nbsp;<b>%3</b>")
            .arg(GUICOMMON_TEXT_DIM, name, value.toHtmlEscaped());
    };

    // String and byte array: length limits and the default (shortened)
    QStringList limits;
    if ( p.isNumeric())
    {
        limits = QStringList({
            field( "min",         fmtVal( p.getMin(), p.getUnit())),
            field( "max",         fmtVal( p.getMax(), p.getUnit())),
            field( "def",         fmtVal( p.getDef(), p.getUnit())),
        });
    }
    else if ( p.isString() || p.isByteArray())
    {
        const QString def = p.defaultText();

        limits = QStringList({
            field( "length",      p.lengthText()),
            field( "def",         ( def.size() > 40 ) ? def.left( 40 ) + QChar( 0x2026 ) : def ),
        });
    }

    // One line, so the details card takes as little height from the table as possible
    const QString html = ( limits + QStringList({
            field( "type",        p.getTypeStr().toUpper()),
            field( "access",      p.getAccess() ? QStringLiteral("RW") : QStringLiteral("RO")),
            field( "persistence", p.getPersistance() ? QStringLiteral("YES") : QStringLiteral("NO")),
        })).join( bullet );

    QLabel* lb = ui->parInfo;           // <- your label
    lb->setTextFormat(Qt::RichText);
    lb->setWordWrap(false);
    lb->setText(html);

    // keep it to 1 line (prevents the buttons from moving)
    const int lines = 1;
    const int h = (lb->fontMetrics().lineSpacing() * lines) + 4; // small padding
    lb->setMinimumHeight(h);
    lb->setMaximumHeight(h);
    lb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Context menu on right mouse click for various parameter options
*
* @param[in]    pos - Mouse cursor position
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::showContextMenu(const QPoint &pos)
{
    QTableWidgetItem* clickedItem = ui->parTableWidget->itemAt(pos);
    if (!clickedItem) return;  // prevent crash on empty space

    int row = clickedItem->row();
    if (row < 0) return;

    // No menu on groupe bars (left click there collapses the groupe)
    if ( isTableRowParameterGroupe( row )) return;

    // Same actions as with normal left click
    cellClicked( row, eParTable_Value );

    execParameterMenu( getParameterIdFromTable( row ), ui->parTableWidget->viewport()->mapToGlobal( pos ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Parameter menu of the table and the tree (right click)
*
* @param[in]    parId       - Parameter ID
* @param[in]    globalPos   - Menu position on screen
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::execParameterMenu(const QString &parId, const QPoint &globalPos)
{
    const Parameter * found = getParameterById( parId );
    if ( nullptr == found ) return;

    // Copy: a completed Read All replaces the parameters while the menu is open
    const Parameter menuPar = *found;

    // Default value as sent in par_set
    const QString defValue = menuPar.defaultCliValue();

    // Shown as the value is (a long string or byte array shortened)
    QString defShown = menuPar.isNumeric() ? defValue : menuPar.defaultText();
    if ( defShown.size() > 32 ) defShown = defShown.left( 32 ) + QChar( 0x2026 );

    // Watch, Control and HEX/BIN are for numbers only
    const bool numeric = menuPar.isNumeric();

    QMenu menu(this);
    QAction* copyAction  = menu.addAction("Copy");
    copyAction->setShortcut(QKeySequence::Copy);  // Ctrl+C
    QAction* defaultAction = menu.addAction(QString("Set to default (%1)").arg(defShown));
    defaultAction->setEnabled( menuPar.getAccess());   // RW only
    QAction* watchAction = menu.addAction("Add to watch");
    watchAction->setEnabled( numeric );

    // One control per parameter on the CTRL page
    QAction* ctrlRemove = nullptr;
    if ( controlIds.contains( parId ))
    {
        ctrlRemove = menu.addAction("Remove from Control");
    }
    else
    {
        // Only one type possible: no submenu
        const QList<int> types = controlTypes( menuPar );
        if ( types.size() > 1 )
        {
            addControlActions( menu.addMenu("Add to Control"), types );
        }
        else
        {
            QAction* ctrlAdd = menu.addAction("Add to Control");
            ctrlAdd->setEnabled( !types.isEmpty());
            if ( !types.isEmpty()) ctrlAdd->setProperty( "controlType", types.first());
        }
    }
    QAction* decAction   = menu.addAction("Display as DEC");
    QAction* hexAction   = menu.addAction("Display as HEX");
    QAction* binAction   = menu.addAction("Display as BIN");
    decAction->setEnabled( numeric );
    hexAction->setEnabled( numeric );
    binAction->setEnabled( numeric );

    QAction* selected = menu.exec( globalPos );

    if ( nullptr == selected ) return;

    if (selected == copyAction)
    {
        // Copy the value text as it is shown
        const QTableWidgetItem * item = getTableItem( ui->parTableWidget, findTableRow( parId ), eParTable_Value );
        const QString valueText = treeView ? parTree->displayText( parId )
                                           : (( nullptr != item ) ? item->text() : menuPar.getValueStr());
        QGuiApplication::clipboard()->setText(valueText);
    }
    else if (selected == defaultAction)
    {
        writeParameter( parId, defValue );
    }
    else if (selected == decAction)
    {
        setDisplayFormat( parId, ePARAMETER_FORMAT_DEC );
    }
    else if (selected == hexAction)
    {
        // Digits by type size; float shows its IEEE 754 bits
        setDisplayFormat( parId, ePARAMETER_FORMAT_HEX );
    }
    else if (selected == binAction)
    {
        // Nibbles of 4 bits; the tree also shows them as bits in the detail card
        setDisplayFormat( parId, ePARAMETER_FORMAT_BIN );
    }
    else if (selected == watchAction)
    {
        // Emit to plot translation unit that new parameter has beed added to watch
        Parameter * par = (Parameter*) getParameterById( parId );

        if ( nullptr != par ) emit addToWatch( par );
    }
    else if (selected == ctrlRemove)
    {
        emit removeFromControl( parId );
    }
    else if ( selected->property( "controlType" ).isValid())
    {
        emit addToControl( menuPar, selected->property( "controlType" ).toInt());
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Control types a parameter can have on the CTRL page
*
* @param[in]    par     - Parameter
* @return       eCONTROL_* types, empty for a string or byte array
*/
////////////////////////////////////////////////////////////////////////////////
QList<int> ParMenu::controlTypes(const Parameter &par)
{
    QList<int> types;

    for ( const int type : { eCONTROL_SWITCH, eCONTROL_SLIDER, eCONTROL_VALUE })
    {
        if ( ControlMenu::isTypeAllowed( par, type )) types.append( type );
    }

    return types;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Add control types (Switch, Slider, Value) to a menu
*
*               Each action carries its eCONTROL_* type in property "controlType".
*
* @param[in]    menu    - Menu
* @param[in]    types   - Types to offer (controlTypes)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::addControlActions(QMenu *menu, const QList<int> &types)
{
    for ( const int type : types )
    {
        const QString name = ( eCONTROL_SWITCH == type ) ? "Switch"
                           : ( eCONTROL_SLIDER == type ) ? "Slider" : "Value";

        menu->addAction( ControlMenu::typeIcon( type ), name )->setProperty( "controlType", type );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Control button of the tree detail panel: add to or remove from CTRL
*
*               The only possible type (read-only parameter: Value) is added
*               right away, several are offered in a menu below the button.
*
* @param[in]    parId       - Parameter ID
* @param[in]    buttonRect  - Button on screen
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::showControlMenu(const QString &parId, const QRect &buttonRect)
{
    const Parameter * found = getParameterById( parId );
    if ( nullptr == found ) return;

    // CTRL reports its controls back right away (controlsChanged ->
    // setControlIds), so controlIds tells whether it worked
    if ( controlIds.contains( parId ))
    {
        emit removeFromControl( parId );
        parTree->controlResult( parId, controlIds.contains( parId ) ? eGUICOMMON_ADD_FAILED : eGUICOMMON_ADD_OK );
        return;
    }

    const Parameter  par   = *found;
    const QList<int> types = controlTypes( par );
    if ( types.isEmpty()) return;

    int type = types.first();

    if ( types.size() > 1 )
    {
        // As wide as the button, below it or above when there is no room
        QMenu menu( this );
        addControlActions( &menu, types );
        menu.setMinimumWidth( buttonRect.width());

        QPoint          pos    = buttonRect.bottomLeft() + QPoint( 0, PARMENU_CONTROL_MENU_GAP );
        const int       height = menu.sizeHint().height();
        const QScreen * screen = QGuiApplication::screenAt( buttonRect.center());
        if (( nullptr != screen ) && (( pos.y() + height ) > screen->availableGeometry().bottom()))
            pos.setY( buttonRect.top() - PARMENU_CONTROL_MENU_GAP - height );

        const QAction * selected = menu.exec( pos );
        if ( nullptr == selected ) return;

        type = selected->property( "controlType" ).toInt();
    }

    emit addToControl( par, type );
    parTree->controlResult( parId, controlIds.contains( parId ) ? eGUICOMMON_ADD_OK : eGUICOMMON_ADD_FAILED );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Result of Add to watch from the PLOT page - SLOT
*
* @param[in]    parId   - Parameter ID
* @param[in]    result  - GuiCommonAddResult
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::watchAddResult(const QString &parId, const int result)
{
    parTree->watchResult( parId, result );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Parameters that have a control on the CTRL page - SLOT
*
* @param[in]    parIds  - Parameter IDs
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setControlIds(const QStringList &parIds)
{
    controlIds = QSet<QString>( parIds.begin(), parIds.end());
    parTree->setControlIds( controlIds );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Read or write request of a CTRL control - SLOT
*
*               Queued per parameter: a newer write replaces a queued one (a
*               dragged slider sends only its latest value) and a read is
*               not added while anything is queued for that parameter.
*
* @param[in]    parId   - Parameter ID
* @param[in]    value   - Value to write as sent in par_set, empty to read
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::controlRequest(const QString &parId, const QString &value)
{
    for ( QPair<QString, QString> &queued : controlQueue )
    {
        if ( queued.first != parId ) continue;

        if ( !value.isEmpty()) queued.second = value;
        return;
    }

    controlQueue.append( qMakePair( parId, value ));
    sendNextControl();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	A PAR command waits for its response
*
*               A PAR command that got no line for PARMENU_CMD_STALE_MS is
*               taken as unanswered, except an import (it times out itself).
*
* @return       true while a response is awaited
*/
////////////////////////////////////////////////////////////////////////////////
bool ParMenu::parCommandPending(void) const
{
    return  ( ePAR_CMD_IDLE != g_par_cmd )
        &&  (( ePAR_CMD_IMPORT == g_par_cmd ) || ( parCmdActivity.elapsed() < PARMENU_CMD_STALE_MS ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	A PAR command or CTRL request waits for its response
*
* @note     The CLI hides the lines received meanwhile, unless verbose.
*
* @return       true while a response is awaited
*/
////////////////////////////////////////////////////////////////////////////////
bool ParMenu::waitsForResponse(void) const
{
    return controlPending || parCommandPending();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Send the next CTRL request when no response is awaited
*
*               An unanswered PAR command (see parCommandPending) is dropped,
*               so the queue never blocks.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::sendNextControl(void)
{
    if ( controlPending || controlQueue.isEmpty()) return;

    if ( ePAR_CMD_IDLE != g_par_cmd )
    {
        if ( parCommandPending())
        {
            controlTimer->start( PARMENU_CONTROL_RETRY_MS );
            return;
        }
        g_par_cmd = ePAR_CMD_IDLE;
    }

    const QPair<QString, QString> request = controlQueue.takeFirst();

    controlId      = request.first;
    controlWrite   = !request.second.isEmpty();
    controlPending = true;

    if ( controlWrite )
    {
        // Writes are shown in the CLI like the ones from this page
        const QString cmd = gs_par_cmd[ePAR_CMD_WRITE] + " " + controlId + "," + request.second;
        emit transmitCommand( cmd );
        emit printCommand( cmd );
    }
    else
    {
        // Reads are not echoed (live values would flood the console)
        emit transmitCommand( gs_par_cmd[ePAR_CMD_READ] + " " + controlId );
    }

    controlTimer->start( PARMENU_CONTROL_TIMEOUT_MS );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Response of a CTRL request
*
* @param[in]    line    - "OK,PAR_GET=v", "OK,PAR_SET=v", "ERR, ..." or "WAR, ..."
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::controlResponse(const QString &line)
{
    controlTimer->stop();
    controlPending = false;

    const QString val = line.section( QLatin1Char( '=' ), 1 ).trimmed();

    if ( line.startsWith( "OK" ) && !val.isEmpty())
    {
        Parameter * par = (Parameter*) getParameterById( controlId );
        if ( nullptr != par ) par->setValueStr( val );

        // Table and tree show the device value too
        showParameterValue( controlId, val );

        emit parameterValueChanged( controlId, val );
    }
    else
    {
        emit controlRequestFailed( controlId );

        // Write refused or limited: show what the device has
        if ( controlWrite ) controlQueue.prepend( qMakePair( controlId, QString()));
    }

    sendNextControl();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Enable all widgets - SLOT
*
* @note     This slot is triggered on COM port OPEN event!
*
*           The parameters of the last read stay (also when another device
*           is connected): the user reads them again.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::enableAllWidgets()
{
    portOpen = true;

    ui->readAllParBtn->setEnabled(true);
    ui->storeAllParBtn->setEnabled(true);
    ui->exportParBtn->setEnabled(true);
    ui->importParBtn->setEnabled(true);
    ui->parWriteValue->setEnabled(true);
    ui->parTableWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    parTree->setPortOpen( true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Disable all widgets - SLOT
*
* @note     This slot is triggered on COM port CLOSE event!
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::disableAllWidgets()
{
    portOpen = false;

    ui->readAllParBtn->setEnabled(false);
    ui->storeAllParBtn->setEnabled(false);
    ui->exportParBtn->setEnabled(false);
    ui->importParBtn->setEnabled(false);
    ui->parWriteValue->setEnabled(false);

    ui->parTableWidget->setContextMenuPolicy(Qt::NoContextMenu);

    // Port lost during a CSV import
    if ( ePAR_CMD_IMPORT == g_par_cmd )
    {
        finishImport( true );
    }

    // A response in progress never ends, the shown parameters stay
    g_par_cmd = ePAR_CMD_IDLE;
    readParams.clear();

    controlQueue.clear();
    controlPending = false;

    writeQueue.clear();

    // Also called from the constructor, before the timers and the tree exist
    if ( nullptr != controlTimer    ) controlTimer->stop();
    if ( nullptr != writeQueueTimer ) writeQueueTimer->stop();
    if ( nullptr != parTree         ) parTree->setPortOpen( false );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	New line received - SLOT
*
* @note     This is invoked on each new line reception from the device
*
*               A CTRL request in progress was sent before any later PAR
*               command, so the first response line is its response.
*
* @param[in]    line
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::newLineReceived(const QString &line)
{
    parCmdActivity.restart();

    if  (   controlPending
        &&  ( line.startsWith( "OK" ) || line.startsWith( "ERR" ) || line.startsWith( "WAR" )))
    {
        controlResponse( line );
        return;
    }

    parseLine( line );

    // A finished PAR command lets queued writes, then CTRL requests go
    sendQueuedWrite();
    sendNextControl();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Parse a received line for the PAR command in progress
*
*           TODO: Make following implementation nicer!!!
*
* @param[in]    line
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::parseLine(const QString &line)
{
    // Groupe path of the last groupe line (":A:B"), empty for the root
    static QStringList par_groupe;


    // TODO: Implement using Cli::CommandType::WatchSave data types!!!


    // Ignore if idle command
    if ( ePAR_CMD_IDLE == g_par_cmd )
    {
        return;
    }

    if ( ePAR_CMD_IMPORT == g_par_cmd )
    {
        importResponse( line );
        return;
    }

    if ( ePAR_CMD_STATUS == g_par_cmd )
    {
        // Error response
        if ( line.contains("ERR", Qt::CaseSensitive))
        {
            // Reset parser
            g_par_cmd = ePAR_CMD_IDLE;

            // Show error
            changePushButtonBgColor( ui->readAllParBtn, GUICOMMON_BRAND_RED);
            readAllBtn_timer->start( 2000 );

            return;
        }

        // End of multi-line response
        else if (line.contains(QStringLiteral(";END")))
        {
            // Reset parser
            g_par_cmd = ePAR_CMD_IDLE;

            // Complete read replaces the parameters
            params = readParams;
            readParams.clear();

            // Show table or tree
            showParameters();
            emit parametersLoaded( params );

            // Show success
            changePushButtonBgColor( ui->readAllParBtn, GUICOMMON_BRAND_GREEN);
            readAllBtn_timer->start( 2000 );

            return;
        }


        // Header marker => reset buffer
        else if (line.startsWith(QStringLiteral(";")))
        {
            // Shown parameters stay until the read is complete
            readParams.clear();
            par_groupe.clear();

            return;
        }

        // Delimiter row (section/title)
        else if (line.startsWith(QStringLiteral(":")))
        {
            // Groupe path, up to 3 levels (":A", ":A:B", ":A:B:C"), each line names
            // the whole chain; ": " is the root. A malformed line becomes one
            // flat groupe (ParameterGroupes::parsePath logs it).
            par_groupe = ParameterGroupes::parsePath( line.mid( 1 ));

            return;
        }
        else
        {
            // Parameter info line (CSV)
            // >>> ID,Name,Value,Default,Min,Max,Unit,Type,Access,Persistance,Description
            // A string Value and Default (type 7) are in double quotes and may
            // hold commas, so the row is split on commas outside quotes. A
            // numeric row that splits into 11 fields on every comma is taken
            // that way, exactly as before quotes existed.
            QStringList parts = line.split(QLatin1Char(','), Qt::KeepEmptyParts);
            const int   plainType = ( parts.size() == 11 ) ? parts.at(7).trimmed().toInt() : -1;

            if (( plainType < ePARAMETER_TYPE_U8 ) || ( plainType > ePARAMETER_TYPE_FLOAT ))
            {
                parts = Parameter::splitCsv( line );
            }

            // Expecting exacly 11 values from the device
            if (parts.size() == 11)
            {
                // Get parameter informations; Value and Default stay in their
                // CLI form (quoted text, hex), Parameter takes them apart by type
                QString         id          = parts.at(0).trimmed();
                QString         name        = parts.at(1).trimmed();
                QString         value       = parts.at(2).trimmed();
                QString         def         = parts.at(3).trimmed();
                QString         min         = parts.at(4).trimmed();
                QString         max         = parts.at(5).trimmed();
                QString         unit        = parts.at(6).trimmed();
                int             type        = parts.at(7).trimmed().toInt();
                bool            rw          = (parts.at(8).trimmed() == QLatin1String("0")) ? false : true;
                bool            persistance = (parts.at(9).trimmed() == QLatin1String("0")) ? false : true;
                QString         describtion = parts.at(10).trimmed();

                // Create parameter table
                Parameter p = Parameter( QString(), id, name, value, unit, def, min, max, rw, persistance, type, describtion );
                p.setGroupePath( par_groupe );
                readParams.append( p );
            }

            return;
        }

        return;
    }

    // ========================= READ RESPONSE =========================
    if (g_par_cmd == ePAR_CMD_READ)
    {
        g_par_cmd = ePAR_CMD_IDLE;

        // Parameter of the par_get
        const QString id  = activeParId;
        Parameter *   par = (Parameter*) getParameterById( id );
        if ( nullptr == par ) return;

        if (line.contains("ERR", Qt::CaseInsensitive))
        {
            // Show error
            flashParameter( id, GUICOMMON_TABLE_BG_ERROR );

            return;
        }
        else if (line.contains("OK", Qt::CaseInsensitive))
        {
            // Everything after the first '=': a string may hold '=' and ','
            const QString val = line.section(QLatin1Char('='), 1).trimmed();

            par->setValueStr( val );
            emit parameterValueChanged( id, par->getValueStr());
            showParameterValue( id, par->getValueStr());

            // Show success
            flashParameter( id, GUICOMMON_TABLE_BG_SUCCESS );

            return;
        }

        return;
    }

    // ========================= STORE RESPONSE =========================
    if (g_par_cmd == ePAR_CMD_STORE)
    {
        g_par_cmd = ePAR_CMD_IDLE;

        if (line.contains("ERR", Qt::CaseSensitive))
        {
            // Show error
            changePushButtonBgColor( ui->storeAllParBtn, GUICOMMON_BRAND_RED);
            storeAllBtn_timer->start( 2000 );

            return;
        }
        else if (line.contains("OK", Qt::CaseSensitive))
        {
            // Show success
            changePushButtonBgColor( ui->storeAllParBtn, GUICOMMON_BRAND_GREEN);
            storeAllBtn_timer->start( 2000 );

            return;
        }

        return;
    }

    // ========================= WRITE RESPONSE =========================
    if (g_par_cmd == ePAR_CMD_WRITE)
    {
        g_par_cmd = ePAR_CMD_IDLE;

        // Parameter of the par_set
        const QString id  = activeParId;
        Parameter *   par = (Parameter*) getParameterById( id );
        if ( nullptr == par ) return;

        if (line.contains("ERR", Qt::CaseSensitive))
        {
            // Show error, tree switch and slider go back to the device value
            flashParameter( id, GUICOMMON_TABLE_BG_ERROR );
            parTree->setValue( id, par->getValueStr());

            return;
        }
        else if (line.contains("WAR", Qt::CaseSensitive))
        {
            // Show warning
            flashParameter( id, GUICOMMON_TABLE_BG_WARNING );
            parTree->setValue( id, par->getValueStr());

            return;
        }
        else if (line.contains("OK", Qt::CaseSensitive))
        {
            // Parse "KEY=VALUE" -> everything after the first '='
            const QString val = line.section(QLatin1Char('='), 1).trimmed();

            // Value within range; a string or byte array within its length limits
            QString   lengthError;
            Parameter written = *par;
            written.setValueStr( val );

            const bool valid = par->isNumeric()
                             ? (( val.toFloat() <= par->getMax()) && ( val.toFloat() >= par->getMin()))
                             : written.checkCliValue( written.getValueStr(), &lengthError );

            if ( valid )
            {
                par->setValueStr( val );
                emit parameterValueChanged( id, par->getValueStr());
                showParameterValue( id, par->getValueStr());

                // Show success
                flashParameter( id, GUICOMMON_TABLE_BG_SUCCESS );
            }

            // Inputed value out of range
            else
            {
                // Show warning
                flashParameter( id, GUICOMMON_TABLE_BG_WARNING );
                parTree->setValue( id, par->getValueStr());
            }
            return;
        }
        return;
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Watch info command received form PLOT menu and requesting
*               to add to watch channels
*
* @return       parId - Parameter ID
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::watchInfoRead(const QString &parId)
{
    // Find paramter by its ID
    Parameter * par = (Parameter*) getParameterById( parId );

    if ( nullptr != par )
    {
        emit addToWatch( par );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Read all button clicked callback
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::on_readAllParBtn_clicked()
{
    emit transmitCommand( gs_par_cmd[ePAR_CMD_STATUS] );
    emit printCommand( gs_par_cmd[ePAR_CMD_STATUS] );
    g_par_cmd = ePAR_CMD_STATUS;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Store all button clicked callback
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::on_storeAllParBtn_clicked()
{
    emit transmitCommand( gs_par_cmd[ePAR_CMD_STORE] );
    emit printCommand( gs_par_cmd[ePAR_CMD_STORE] );
    g_par_cmd = ePAR_CMD_STORE;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Read a parameter value from the device (par_get)
*
* @param[in]    parId   - Parameter ID
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::readParameter(const QString &parId)
{
    if ( !portOpen || ( nullptr == getParameterById( parId ))) return;

    const QString cmd = gs_par_cmd[ePAR_CMD_READ] + " " + parId;
    emit transmitCommand( cmd );
    emit printCommand( cmd );
    g_par_cmd   = ePAR_CMD_READ;
    activeParId = parId;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Write new value of a parameter to the device (par_set)
*
*               Out-of-range values are not sent, the row flashes as warning.
*               While another PAR command waits for its response the write is
*               queued (a newer value for the same parameter replaces it), so
*               a response is never matched to the wrong parameter.
*
* @param[in]    parId   - Parameter ID
* @param[in]    value   - New value as sent in par_set
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::writeParameter(const QString &parId, const QString &value)
{
    const Parameter * par = getParameterById( parId );

    if (( nullptr == par ) || !portOpen ) return;

    // Send only if parameter value inside valid range; a string or byte
    // array within its length limits and the command line length (the
    // editors say why before they get here)
    QString error;
    const bool valid = par->isNumeric()
                     ? !(( value.toFloat() > par->getMax()) || ( value.toFloat() < par->getMin()))
                     : par->checkCliValue( value, &error );

    if ( !valid )
    {
        if ( !error.isEmpty()) qWarning() << "PAR: write of" << parId << "refused:" << error;

        // Show warning, tree switch and slider go back to the device value
        flashParameter( parId, GUICOMMON_TABLE_BG_WARNING );
        parTree->setValue( parId, par->getValueStr());
        return;
    }

    if ( parCommandPending())
    {
        for ( QPair<QString, QString> &queued : writeQueue )
        {
            if ( queued.first == parId )
            {
                queued.second = value;
                return;
            }
        }

        writeQueue.append( qMakePair( parId, value ));
        writeQueueTimer->start( PARMENU_WRITE_RETRY_MS );
        return;
    }

    // Send comamnd
    const QString cmd = gs_par_cmd[ePAR_CMD_WRITE] + " " + parId + "," + value;
    emit transmitCommand( cmd );
    emit printCommand( cmd );
    g_par_cmd   = ePAR_CMD_WRITE;
    activeParId = parId;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Send the next queued write once no PAR command waits
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::sendQueuedWrite(void)
{
    if ( writeQueue.isEmpty()) return;

    if ( parCommandPending())
    {
        writeQueueTimer->start( PARMENU_WRITE_RETRY_MS );
        return;
    }

    const QPair<QString, QString> write = writeQueue.takeFirst();
    writeParameter( write.first, write.second );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Show a new device value of a parameter in the table and the tree
*
* @param[in]    parId   - Parameter ID
* @param[in]    value   - Value text from the device
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::showParameterValue(const QString &parId, const QString &value)
{
    QTableWidgetItem * val_item = getTableItem( ui->parTableWidget, findTableRow( parId ), eParTable_Value );

    if ( nullptr != val_item )
    {
        // In the format chosen with Display as HEX/BIN, from the new value
        const Parameter * par  = getParameterById( parId );
        QString           text = value;
        if ( nullptr != par )
        {
            Parameter shown = *par;
            shown.setValueStr( value );
            text = shown.formatText( displayFormat.value( parId, ePARAMETER_FORMAT_DEC ));
        }

        val_item->setText( text );
        val_item->setTextAlignment( Qt::AlignRight | Qt::AlignVCenter );
    }

    parTree->setValue( parId, value );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Show a parameter value as DEC, HEX or BIN (Display as ...)
*
*               The format stays for the session, also when the value is
*               read or written again and after Read All.
*
* @param[in]    parId   - Parameter ID
* @param[in]    format  - ParameterFormat
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setDisplayFormat(const QString &parId, const int format)
{
    const Parameter * par = getParameterById( parId );
    if ( nullptr == par ) return;

    if ( ePARAMETER_FORMAT_DEC == format ) displayFormat.remove( parId );
    else                                   displayFormat.insert( parId, format );

    QTableWidgetItem * val_item = getTableItem( ui->parTableWidget, findTableRow( parId ), eParTable_Value );

    if ( nullptr != val_item ) val_item->setText( par->formatText( format ));

    parTree->setDisplayFormat( parId, format );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Short row flash of a parameter (read/write feedback), table and tree
*
* @param[in]    parId   - Parameter ID
* @param[in]    color   - GUICOMMON_TABLE_BG_* colour
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::flashParameter(const QString &parId, const QColor &color)
{
    const int row = findTableRow( parId );

    if ( row >= 0 ) setTableRowBg( row, color );

    parTree->flash( parId, color );
    readWritePar_timer->start( 500 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Enter click on new parameter value entry
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::on_parWriteValue_returnPressed()
{
    const QString     parId = getParameterIdFromTable( ui->parTableWidget->currentRow());
    const Parameter * par   = getParameterById( parId );

    // String or byte array: checked here, so the user learns why a value is
    // refused; the text stays for another try
    if (( nullptr != par ) && !par->isNumeric())
    {
        QString cli;
        QString error;

        if ( !par->cliValueFromInput( ui->parWriteValue->text(), &cli, &error ))
        {
            flashParameter( parId, GUICOMMON_TABLE_BG_WARNING );
            QMessageBox::warning( this, "Write parameter", QString( "%1 is not written.\n\n%2" ).arg( par->getName(), error ));
            return;
        }

        writeParameter( parId, cli );
        return;
    }

    writeParameter( parId, ui->parWriteValue->text());

    // Clear input
    ui->parWriteValue->clear();

}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Find table row of a parameter
*
* @param[in]    parId   - Parameter ID
* @return       Row, -1 if the parameter is not in the table
*/
////////////////////////////////////////////////////////////////////////////////
int ParMenu::findTableRow(const QString &parId) const
{
    // Groupe rows have an empty ID: no parameter, no row
    if ( parId.isEmpty()) return -1;

    for ( int row = 0; row < ui->parTableWidget->rowCount(); row++ )
    {
        const QTableWidgetItem * id_item = getTableItem( ui->parTableWidget, row, eParTable_Id );

        if (( nullptr != id_item ) && ( id_item->text() == parId ))
        {
            return row;
        }
    }

    return -1;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Export button clicked - save parameter values to a CSV file
*
*               Lines starting with '#' hold export info, then a header row
*               and one row per parameter. Import uses only ID and Value.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::on_exportParBtn_clicked()
{
    if ( params.isEmpty())
    {
        QMessageBox::information( this, "Export parameters", "No parameters to export. Read them from the device first (Read All)." );
        return;
    }

    const QString name = GuiCommonExportFileName( "par", "csv" );
    const QString path = QFileDialog::getSaveFileName( this, "Export parameters", QDir( fileDir ).filePath( name ),
                                                       "CSV files (*.csv);;All files (*)" );
    if ( path.isEmpty()) return;

    fileDir = QFileInfo( path ).absolutePath();

    QFile file( path );

    if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ))
    {
        QMessageBox::warning( this, "Export parameters", "Cannot write file:\n" + file.errorString());
        return;
    }

    QTextStream out( &file );
    out << "# Shell utility V" << APP_VERSION << " parameter export\n";
    out << "# Exported " << QDateTime::currentDateTime().toString( "yyyy-MM-dd HH:mm:ss" ) << "\n";
    out << "# Import writes the Value column of RW parameters, other columns are informative\n";
    out << "ID,Name,Value,Unit,Default,Min,Max,Type,Access,Group\n";

    // A string value and default always in double quotes with '"' doubled
    // (also an empty one, ""), a byte array as upper-case hex without spaces;
    // Min and Max of both are the length limits
    for ( const Parameter &par : std::as_const( params ))
    {
        const bool    data  = par.isString() || par.isByteArray();
        const QString value = data ? par.getValueStr()    : Parameter::csvField( par.getValueStr());
        const QString def   = data ? par.defaultCliValue() : Parameter::csvField( par.toCliValue( par.getDef()));

        const QStringList fields =
        {
            Parameter::csvField( par.getId()), Parameter::csvField( par.getName()), value, Parameter::csvField( par.getUnit()),
            def, Parameter::csvField( par.toCliValue( par.getMin())), Parameter::csvField( par.toCliValue( par.getMax())),
            Parameter::csvField( par.getTypeStr()), par.getAccess() ? "RW" : "RO", Parameter::csvField( par.getGroupe()),
        };

        out << fields.join( ',' ) << "\n";
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Import button clicked - write parameter values from a CSV file
*
*               Every value is checked first (known RW parameter, number,
*               integer for integer types, range); only changed values are
*               written, after confirmation, one par_set at a time.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::on_importParBtn_clicked()
{
    if ( params.isEmpty())
    {
        QMessageBox::information( this, "Import parameters", "Read the parameters from the device first (Read All)." );
        return;
    }

    const QString path = QFileDialog::getOpenFileName( this, "Import parameters", fileDir,
                                                       "CSV files (*.csv);;All files (*)" );
    if ( path.isEmpty()) return;

    fileDir = QFileInfo( path ).absolutePath();

    QFile file( path );

    if ( !file.open( QIODevice::ReadOnly | QIODevice::Text ))
    {
        QMessageBox::warning( this, "Import parameters", "Cannot read file:\n" + file.errorString());
        return;
    }

    QTextStream in( &file );
    int  idCol = -1, valueCol = -1;
    int  rows = 0, unknown = 0, readOnly = 0, invalid = 0, outOfRange = 0, unchanged = 0;
    QList<QPair<QString, QString>> queue;
    QStringList refused;    // Why string and byte array values are skipped

    while ( !in.atEnd())
    {
        const QString line = in.readLine().trimmed();

        if ( line.isEmpty() || line.startsWith( '#' )) continue;

        // Split like a par_info row; fields without their quotes, trimmed. A
        // string value keeps its spaces (rawFields).
        const QStringList rawFields = Parameter::splitCsv( line );
        QStringList       fields;
        for ( const QString &field : rawFields ) fields.append( Parameter::csvUnquote( field ).trimmed());

        // Header row locates the columns
        if ( idCol < 0 )
        {
            for ( int i = 0; i < fields.size(); i++ )
            {
                if ( 0 == fields[i].compare( "ID",    Qt::CaseInsensitive )) idCol    = i;
                if ( 0 == fields[i].compare( "Value", Qt::CaseInsensitive )) valueCol = i;
            }

            if (( idCol < 0 ) || ( valueCol < 0 ))
            {
                QMessageBox::warning( this, "Import parameters", "File has no header row with \"ID\" and \"Value\" columns." );
                return;
            }
            continue;
        }

        if (( fields.size() <= idCol ) || ( fields.size() <= valueCol )) { invalid++; continue; }

        rows++;

        const Parameter * par = getParameterById( fields[idCol] );
        bool  isNumber = false;
        const double value = fields[valueCol].toDouble( &isNumber );

        if ( nullptr == par )               { unknown++;    continue; }
        if ( !par->getAccess())             { readOnly++;   continue; }

        // String: the text in quotes as it is; byte array: hex. Checked like
        // a typed value (characters, length, command line), compared as
        // text or bytes.
        if ( !par->isNumeric())
        {
            const QString input = par->isString() ? Parameter::csvUnquote( rawFields[valueCol] ) : fields[valueCol];
            QString       cli;
            QString       error;

            if ( !par->cliValueFromInput( input, &cli, &error ))
            {
                invalid++;
                refused.append( QString( "%1 (%2): %3" ).arg( par->getId(), par->getName(), error ));
                continue;
            }

            if ( cli == par->getValueStr())  { unchanged++;  continue; }

            queue.append( qMakePair( par->getId(), cli ));
            continue;
        }

        // Integer types must not carry decimals
        const bool integer = par->isInteger();
        if ( !isNumber || ( integer && ( value != std::floor( value ))))
                                            { invalid++;    continue; }

        if (( value < par->getMin()) || ( value > par->getMax()))
                                            { outOfRange++; continue; }

        if ( static_cast<float>( value ) == par->getValue())
                                            { unchanged++;  continue; }

        queue.append( qMakePair( par->getId(), par->toCliValue( value )));
    }

    QString summary = QString( "%1 parameter rows in the file.\n\n" ).arg( rows );
    summary += QString( "To write:\t%1\n" ).arg( queue.size());
    summary += QString( "Unchanged:\t%1\n" ).arg( unchanged );
    if ( readOnly   ) summary += QString( "Read-only:\t%1 (skipped)\n" ).arg( readOnly );
    if ( unknown    ) summary += QString( "Unknown ID:\t%1 (skipped)\n" ).arg( unknown );
    if ( invalid    ) summary += QString( "Invalid value:\t%1 (skipped)\n" ).arg( invalid );
    if ( outOfRange ) summary += QString( "Out of range:\t%1 (skipped)\n" ).arg( outOfRange );

    // Strings and byte arrays: say why (first few)
    if ( !refused.isEmpty())
    {
        summary += "\n" + refused.mid( 0, 5 ).join( "\n" ) + "\n";
        if ( refused.size() > 5 ) summary += QString( "... and %1 more\n" ).arg( refused.size() - 5 );
    }

    if ( queue.isEmpty())
    {
        QMessageBox::information( this, "Import parameters", summary + "\nNothing to write." );
        return;
    }

    if ( QMessageBox::Yes != QMessageBox::question( this, "Import parameters",
                                                    summary + "\nWrite the changed values to the device?" ))
    {
        return;
    }

    importQueue  = queue;
    importOk     = 0;
    importFailed = 0;

    // No other command while the writes run
    ui->readAllParBtn->setEnabled( false );
    ui->storeAllParBtn->setEnabled( false );
    ui->exportParBtn->setEnabled( false );
    ui->importParBtn->setEnabled( false );

    sendNextImport();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Send next queued import write, finish when all are done
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::sendNextImport(void)
{
    importTimer->stop();

    if ( importQueue.isEmpty())
    {
        finishImport( false );
        return;
    }

    const QPair<QString, QString> write = importQueue.takeFirst();
    const QString cmd = gs_par_cmd[ePAR_CMD_WRITE] + " " + write.first + "," + write.second;

    importId  = write.first;
    g_par_cmd = ePAR_CMD_IMPORT;

    emit transmitCommand( cmd );
    emit printCommand( cmd );

    importTimer->start( PARMENU_IMPORT_TIMEOUT_MS );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Response line of an import write
*
* @param[in]    line    - Received line
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::importResponse(const QString &line)
{
    if ( line.contains( "ERR", Qt::CaseSensitive ) || line.contains( "WAR", Qt::CaseSensitive ))
    {
        importFailed++;
    }
    else if ( line.contains( "OK", Qt::CaseSensitive ))
    {
        // "OK, ...=VALUE": value as set by the device, everything after the
        // first '='. An empty byte array is a value too.
        Parameter * par = (Parameter*) getParameterById( importId );
        const QString val = line.section( QLatin1Char( '=' ), 1 ).trimmed();

        if (( nullptr != par ) && ( !val.isEmpty() || ( par->isByteArray() && line.contains( '=' ))))
        {
            par->setValueStr( val );
            emit parameterValueChanged( importId, par->getValueStr());
        }
        importOk++;
    }
    else
    {
        // Not the response (e.g. debug output)
        return;
    }

    sendNextImport();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	End import, refresh table and report result
*
* @param[in]    aborted - Port closed during import
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::finishImport(bool aborted)
{
    importTimer->stop();
    importQueue.clear();
    importId.clear();
    g_par_cmd = ePAR_CMD_IDLE;

    if ( aborted )
    {
        // Buttons stay disabled until the port opens again
        return;
    }

    ui->readAllParBtn->setEnabled( true );
    ui->storeAllParBtn->setEnabled( true );
    ui->exportParBtn->setEnabled( true );
    ui->importParBtn->setEnabled( true );

    // Show written values (rebuild respects "Show only changed" and search)
    showParameters();

    QString text = QString( "Written: %1\nFailed: %2" ).arg( importOk ).arg( importFailed );
    text += "\n\nValues are active now. Press \"Store All\" to keep them after a device reset.";

    if ( importFailed > 0 )
    {
        QMessageBox::warning( this, "Import parameters", text );
    }
    else
    {
        QMessageBox::information( this, "Import parameters", text );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	"Showed only change" checkbox state changed
*
* @param[in]    arg1 - Current state of checkbox
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::on_showOnlyChanged_checkStateChanged(const Qt::CheckState &arg1)
{
    (void) arg1;

    showParameters();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Show the parameters in the table or the tree, whichever is on
*
*               Applies "Show only changed", search and collapsed groupes, and
*               selects the selected parameter again when it is still shown.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::showParameters(void)
{
    const bool onlyChanged = ui->showOnlyChanged->isChecked();

    if ( treeView )
    {
        parTree->setParameters( params, onlyChanged, hideGroupsSwitch->isChecked());
        parTree->applyFilter( ui->parSearch->text().trimmed(), collapsedGroupes );
        return;
    }

    if ( onlyChanged )
    {
        showTableOnlyChanged();
    }
    else
    {
        showTable();
    }

    const int row = findTableRow( selectedParId );

    if ( row >= 0 )
    {
        ui->parTableWidget->setCurrentCell( row, eParTable_Value );
        cellClicked( row, eParTable_Value );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    	Show the parameters as tree or as table - SLOT
*
*               Set by the Settings page (Parameter view). In tree view the
*               toolbar card keeps its height and the tree cards take the rest.
*
* @param[in]    on  - Tree view on
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ParMenu::setTreeView(const bool on)
{
    treeView = on;

    // Tree: toolbar in a card above the details, the tree gets the full height.
    // Table: toolbar row above the table, as before.
    arrangeToolbar( on );
    if ( on )
    {
        parTree->setToolbar( parToolbar );
    }
    else
    {
        ui->parTableLayout->insertWidget( 0, parToolbar );
        parTree->setToolbar( nullptr );
    }
    parToolbar->show();

    ui->parTableBox->setVisible( !on );
    ui->parDetailBox->setVisible( !on );
    parTree->setVisible( on );

    QVBoxLayout * page = ui->parPageLayout;
    page->setStretch( page->indexOf( ui->parTableBox ), on ? 0 : 1 );
    page->setStretch( page->indexOf( parTree ),         on ? 1 : 0 );

    // Only the shown view is kept up to date while searching or reading
    showParameters();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////


