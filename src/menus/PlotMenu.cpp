// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      PlotMenu.cpp
*@brief     Real-time plotting of watched channels (QCustomPlot backend)
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup "PLOT_MENU"
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "PlotMenu.h"
#include "ui_PlotMenu.h"
#include "PlotSettings.h"
#include "SettingsPopup.h"
#include "ToggleSwitch.h"

#include <QCheckBox>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>
#include <QDialog>
#include <QColorDialog>
#include <QMenu>
#include <QAction>
#include <QButtonGroup>
#include <QPointer>
#include <QSlider>
#include <QLabel>
#include <QToolButton>
#include <QVariantAnimation>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>
#include <map>
#include <QGuiApplication>
#include <limits>

#include "GuiCommon.h"
#include "core/AppSettings.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 *  Plot redraw interval (~30 fps).
 *  Decouples stream data rate from render rate.
 *
 *  Unit: ms
 */
#define PLOTMENU_REDRAW_INTERVAL_MS  ( 33 )

/**
 *  Watch channels sidebar width, also the minimum it can be dragged to
 *
 *  Unit: px
 */
#define PLOTMENU_SIDEBAR_WIDTH       ( 380 )

/**
 *  Width the plot card keeps when the sidebar is dragged wider
 *
 *  Unit: px
 */
#define PLOTMENU_PLOT_MIN_WIDTH      ( 300 )

// Sidebar collapse/expand animation duration
#define PLOTMENU_SIDEBAR_ANIM_MS     ( 200 )

/**
 *  Streaming indicator dot blinks every this many redraw ticks (~0.5 s)
 */
#define PLOTMENU_STREAM_BLINK_TICKS  ( 15 )

/**
 *  Extra samples kept past the visible window to avoid boundary blanking.
 */
#define PLOTMENU_DATA_MARGIN         ( 64 )

/**
 *  Samples per channel the live buffer keeps at least (more than the window,
 *  so the view can be zoomed out and dragged back also without a recording)
 */
#define PLOTMENU_LIVE_MIN_SAMPLES    ( 60000 )

/**
 *  Tooltip of the Record button
 */
#define PLOTMENU_RECORD_TOOLTIP      "Write every stream sample to a CSV file while it arrives, until Stop recording or a disconnect"

/**
 *  Watch table font — slightly smaller than the global table font to fit all
 *  columns inside the narrow sidebar.
 */
static const QFont k_watchTableFont   ( GUICOMMON_FONT_FAMILY, 11, QFont::Normal, false );
static const QFont k_watchTableFontSel( GUICOMMON_FONT_FAMILY, 11, QFont::Bold,   false );

/**
 *  Watch table columns
 */
enum
{
    eWatchTableCol_Color = 0, /**< Signal colour picker */
    eWatchTableCol_Ch,        /**< Channel name */
    eWatchTableCol_Value,     /**< Current value */
    eWatchTableCol_Unit,      /**< Unit */
    eWatchTableCol_Plot,      /**< Panel assignment combo */
    eWatchTableCol_Remove,    /**< Remove button */

    eWatchTableColNumOf
};

////////////////////////////////////////////////////////////////////////////////
// Static helpers (carried forward)
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Safe table-item accessor — returns nullptr instead of crashing
*
* @param[in]    table   - Table widget to query
* @param[in]    row     - Row index
* @param[in]    col     - Column index
* @return       Table item pointer, nullptr if indices are out of range
*/
////////////////////////////////////////////////////////////////////////////////
static QTableWidgetItem* getTableItem(const QTableWidget *table, int row, int col)
{
    if (!table) return nullptr;
    if (row < 0 || row >= table->rowCount()) return nullptr;
    if (col < 0 || col >= table->columnCount()) return nullptr;
    return table->item(row, col);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Return the nearest "nice" fraction (1, 2, 5, 10) for axis tick spacing
*
* @param[in]    x       - Input value (normalised tick step)
* @param[in]    roundUp - If true round up, otherwise round down
* @return       Nice fraction value
*/
////////////////////////////////////////////////////////////////////////////////
static qreal niceFraction(qreal x, bool roundUp)
{
    if (x <= 0) return 1.0;
    if (roundUp) {
        if (x <= 1.0) return 1.0;
        if (x <= 2.0) return 2.0;
        if (x <= 5.0) return 5.0;
        return 10.0;
    } else {
        if (x < 2.0)  return 1.0;
        if (x < 5.0)  return 2.0;
        if (x < 10.0) return 5.0;
        return 10.0;
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Compute a "nice" axis range and tick step for a data interval
*
* @param[in]    dataMin     - Minimum data value
* @param[in]    dataMax     - Maximum data value
* @param[in]    targetTicks - Desired number of tick marks
* @param[out]   niceMin     - Computed axis minimum
* @param[out]   niceMax     - Computed axis maximum
* @param[out]   tickStep    - Computed tick interval
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
static void computeNiceAxis(qreal dataMin, qreal dataMax, int targetTicks,
                             qreal &niceMin, qreal &niceMax, qreal &tickStep)
{
    if (!std::isfinite(dataMin) || !std::isfinite(dataMax) || dataMin == dataMax) {
        dataMin -= 0.5; dataMax += 0.5;
    }
    const qreal span    = std::max<qreal>(std::abs(dataMax - dataMin), 1e-12);
    const qreal rawStep = span / std::max(2, targetTicks - 1);
    const qreal exp10   = std::pow(10.0, std::floor(std::log10(rawStep)));
    tickStep            = niceFraction(rawStep / exp10, true) * exp10;
    niceMin = std::floor(dataMin / tickStep) * tickStep;
    niceMax = std::ceil (dataMax / tickStep) * tickStep;
    if (int(std::round((niceMax - niceMin) / tickStep)) + 1 < 2)
        niceMax = niceMin + tickStep;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Choose a printf format string that matches the magnitude of a tick step
*
* @param[in]    step    - Tick interval value
* @return       printf-style format string (e.g. "%.2f")
*/
////////////////////////////////////////////////////////////////////////////////
static QString formatForStep(qreal step)
{
    step = std::fabs(step);
    if      (step >= 1.0)    return "%.0f";
    else if (step >= 0.1)    return "%.1f";
    else if (step >= 0.01)   return "%.2f";
    else if (step >= 0.001)  return "%.3f";
    else if (step >= 0.0001) return "%.4f";
    else                     return "%.6f";
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Scatter style of a channel's sample points
*
*           A pre-drawn dot, copied per point: drawing each point as an
*           ellipse is several times slower with many samples. The dot is a
*           little wider than the line, so it stands out on it.
*
* @param[in]    color       - Channel colour (with its opacity)
* @param[in]    lineWidth   - Width of the channel's line, px
* @param[in]    show        - false: no points
* @return       Scatter style
*/
////////////////////////////////////////////////////////////////////////////////
static QCPScatterStyle pointsStyle(const QColor &color, int lineWidth, bool show)
{
    if (!show) return QCPScatterStyle(QCPScatterStyle::ssNone);

    const int diameter = lineWidth + 4;
    const int size     = diameter + 2;     // Room for the antialiased edge

    QPixmap pix(size, size);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QPointF(size / 2.0, size / 2.0), diameter / 2.0, diameter / 2.0);

    return QCPScatterStyle(pix);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Stylesheet of a watch table colour button
*
* @param[in]    color   - Channel colour
* @param[in]    opacity - Channel opacity, %
* @return       Stylesheet
*/
////////////////////////////////////////////////////////////////////////////////
static QString swatchStyle(const QColor &color, int opacity)
{
    return QString("QPushButton { background-color:rgba(%1,%2,%3,%4); border:1px solid #777; border-radius:2px; }"
                   "QPushButton:hover { border:1px solid #ccc; }")
            .arg(color.red()).arg(color.green()).arg(color.blue())
            .arg(qRound(opacity * 2.55));
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PLOT_MENU_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Constructor
*
*           Builds the entire layout in C++.  PlotMenu.ui is still loaded
*           (providing named button widgets) but its layout is replaced by the
*           new two-column design: plots on the left, sidebar on the right.
*
* @param[in]    parent - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
PlotMenu::PlotMenu(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PlotMenu)
{
    ui->setupUi(this);
    disableAllWidgets();

    // ---- Replace layout from setupUi with the new two-column design ----
    // Deleting the layout removes it and its sub-layouts but leaves all widget
    // children of `this` alive so we can reuse the button widgets below.
    delete this->layout();

    // Hide widgets from the old layout that we no longer use
    ui->plot->hide();
    ui->watchTable->hide();

    // ---- Plot card ----
    QGroupBox *plotCard = new QGroupBox(this);
    plotCard->setProperty("card", true);
    plotCard->setObjectName("plotCard");    // background of the plots in style.css
    m_plotCard = plotCard;

    // ---- Initialise all 5 QCustomPlot panels ----
    m_plotArea = new QWidget(plotCard);
    m_plotAreaLayout = new QVBoxLayout(m_plotArea);
    m_plotAreaLayout->setSpacing(2);
    m_plotAreaLayout->setContentsMargins(0, 0, 0, 0);

    for (int p = 0; p < k_maxPanels; p++)
    {
        initPanel(p);
        m_plotAreaLayout->addWidget(m_panels[p].plot);
        m_panels[p].plot->setVisible(false);
    }

    // Panel 1 always starts active
    m_panels[0].active = true;
    m_panels[0].plot->setVisible(true);

    // User settings: window length and Y scale (not the rate, it is set in
    // the device)
    windowS    = AppSettings::value(AppSettingsKey::PlotWindowS, windowS).toInt();
    m_viewSpan = windowS;
    for (int p = 0; p < k_maxPanels; p++)
    {
        m_panels[p].autoYScale = AppSettings::value(AppSettingsKey::PlotAutoYScale, m_panels[p].autoYScale).toBool();
        m_panels[p].yMin       = AppSettings::value(AppSettingsKey::PlotYMin, m_panels[p].yMin).toFloat();
        m_panels[p].yMax       = AppSettings::value(AppSettingsKey::PlotYMax, m_panels[p].yMax).toFloat();

        if (!m_panels[p].autoYScale)
            m_panels[p].plot->yAxis->setRange(m_panels[p].yMin, m_panels[p].yMax);
    }
    updateWindowSamples();

    QVBoxLayout *plotCardLayout = new QVBoxLayout(plotCard);
    plotCardLayout->setContentsMargins(6, 6, 6, 6);
    plotCardLayout->addWidget(m_plotArea);

    // ---- Sidebar card ----
    // Its width is set by the clip below, so watch table content never
    // squeezes it or steals plot area
    QGroupBox *sidebar = new QGroupBox(this);
    sidebar->setProperty("card", true);
    QVBoxLayout *sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setSpacing(8);

    // Separator helper
    auto makeSep = [](QWidget *parent) -> QFrame* {
        QFrame *f = new QFrame(parent);
        f->setProperty("separator", true);
        f->setFixedHeight(1);
        return f;
    };

    QLabel *sidebarTitle = new QLabel("Watch channels", sidebar);
    sidebarTitle->setProperty("cardTitle", true);

    // Streaming indicator right of the title
    m_streamLabel = new QLabel(sidebar);
    m_streamLabel->setTextFormat(Qt::RichText);
    m_streamLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    // Pop-out button for the whole page
    m_popOutBtn = createPopOutButton(sidebar);

    QHBoxLayout *titleRow = new QHBoxLayout();
    titleRow->addWidget(sidebarTitle);
    titleRow->addStretch(1);
    titleRow->addWidget(m_streamLabel);
    titleRow->addSpacing(8);
    titleRow->addWidget(m_popOutBtn);
    sidebarLayout->addLayout(titleRow);
    updateStreamIndicator();

    // Reset Plots button (created here — not in .ui)
    m_resetPlotsBtn = new QPushButton("Reset Plots", sidebar);
    connect(m_resetPlotsBtn, &QPushButton::clicked, this, &PlotMenu::onResetPlotsClicked);

    for (QPushButton *btn : { m_resetPlotsBtn, ui->settingsBtn, ui->watchSaveBtn, ui->readWatchBtn, ui->clearBtn })
        btn->setProperty("secondary", true);

    ui->startStopBtn->setProperty("primary", true);

    // Reset Plots  +  Settings
    QHBoxLayout *row1 = new QHBoxLayout();
    row1->setSpacing(8);
    row1->addWidget(m_resetPlotsBtn);
    row1->addWidget(ui->settingsBtn);
    sidebarLayout->addLayout(row1);

    // Save Watch  +  Read Watch
    QHBoxLayout *row2 = new QHBoxLayout();
    row2->setSpacing(8);
    row2->addWidget(ui->watchSaveBtn);
    row2->addWidget(ui->readWatchBtn);
    sidebarLayout->addLayout(row2);

    // Record the stream to a CSV file, view a recording (import works
    // without a device)
    m_recordBtn = new QPushButton("Record", sidebar);
    m_recordBtn->setIcon(recordIcon(false));
    m_recordBtn->setIconSize(QSize(14, 14));
    m_importBtn = new QPushButton("Import data", sidebar);
    m_importBtn->setToolTip("Load a recording (CSV file) to view it, also without a device");
    for (QPushButton *btn : { m_recordBtn, m_importBtn })
        btn->setProperty("secondary", true);
    connect(m_recordBtn, &QPushButton::clicked, this, &PlotMenu::toggleRecording);
    connect(m_importBtn, &QPushButton::clicked, this, &PlotMenu::importStream);

    QHBoxLayout *row3 = new QHBoxLayout();
    row3->setSpacing(8);
    row3->addWidget(m_recordBtn);
    row3->addWidget(m_importBtn);
    sidebarLayout->addLayout(row3);

    m_recordLabel = new QLabel(sidebar);
    m_recordLabel->setTextFormat(Qt::RichText);
    m_recordLabel->setVisible(false);
    m_recordLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // long file names must not widen the sidebar
    sidebarLayout->addWidget(m_recordLabel);

    // Copy all shown plot areas to the clipboard
    m_copyImageBtn = new QPushButton("Copy plot image", sidebar);
    m_copyImageBtn->setProperty("secondary", true);
    m_copyImageBtn->setToolTip("Copy the shown plots to the clipboard as an image");
    connect(m_copyImageBtn, &QPushButton::clicked, this, &PlotMenu::copyPlotImage);

    // Back to the newest samples after dragging or zooming while streaming
    m_followBtn = new QPushButton("Follow live", sidebar);
    m_followBtn->setProperty("secondary", true);
    m_followBtn->setToolTip("Show the newest samples again (dragging the view to the end does the same)");
    m_followBtn->setEnabled(false);
    connect(m_followBtn, &QPushButton::clicked, this, &PlotMenu::followLive);

    QHBoxLayout *row4 = new QHBoxLayout();
    row4->setSpacing(8);
    row4->addWidget(m_copyImageBtn);
    row4->addWidget(m_followBtn);
    sidebarLayout->addLayout(row4);

    sidebarLayout->addWidget(makeSep(sidebar));

    // Watch channel table — stretches to fill available space
    m_watchTable = new QTableWidget(sidebar);
    setupWatchTable();
    sidebarLayout->addWidget(m_watchTable, 1);

    // Clear  +  Run/Stop at the very bottom
    QHBoxLayout *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(8);
    bottomRow->addWidget(ui->clearBtn);
    bottomRow->addWidget(ui->startStopBtn);
    sidebarLayout->addLayout(bottomRow);


    // ---- Collapsible, resizable sidebar ----
    // The sidebar keeps its width inside a clip widget whose width is
    // animated; the sidebar stays right-aligned in it, so it slides out to
    // the right instead of being squeezed. Expanded, the clip is as wide as
    // the sidebar was dragged (its size hint), at least PLOTMENU_SIDEBAR_WIDTH.
    m_sidebar      = sidebar;
    m_sidebarWidth = PLOTMENU_SIDEBAR_WIDTH;
    m_sidebarClip  = new PlotMenu_SidebarClip(sidebar, this);
    m_sidebarClip->setMinimumHeight(sidebar->minimumSizeHint().height());

    // Half-pill handle on the sidebar's left edge, also shown when collapsed
    m_sidebarHandle = new QToolButton(this);
    m_sidebarHandle->setObjectName("plotSidebarHandle");
    m_sidebarHandle->setFixedSize(20, 64);
    m_sidebarHandle->setCursor(Qt::PointingHandCursor);
    connect(m_sidebarHandle, &QToolButton::clicked, this, &PlotMenu::toggleSidebar);

    m_sidebarAnim = new QVariantAnimation(this);
    m_sidebarAnim->setDuration(PLOTMENU_SIDEBAR_ANIM_MS);
    m_sidebarAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_sidebarAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value)
    {
        m_sidebarClip->setFixedWidth(value.toInt());
    });
    connect(m_sidebarAnim, &QVariantAnimation::finished, this, [this]()
    {
        // Collapsed: hidden, so it takes no focus and no layout work
        m_sidebar->setVisible(!m_sidebarCollapsed);
        if (!m_sidebarCollapsed) setSidebarResizable();
    });
    updateSidebarHandle();

    // Handle column: the strip next to the sidebar's left edge is dragged to
    // resize it (eventFilter), like a column border in a spreadsheet
    m_sidebarGrip = new QWidget(this);
    m_sidebarGrip->installEventFilter(this);
    QVBoxLayout *handleColumn = new QVBoxLayout(m_sidebarGrip);
    handleColumn->setContentsMargins(0, 12, 0, 0);
    handleColumn->addWidget(m_sidebarHandle);
    handleColumn->addStretch(1);
    setSidebarResizable();

    // ---- Two-column body: plots | handle + sidebar ----
    QHBoxLayout *columnsLayout = new QHBoxLayout();
    columnsLayout->setSpacing(0);
    columnsLayout->addWidget(plotCard, 1);  // fills remaining space
    columnsLayout->addSpacing(6);
    columnsLayout->addWidget(m_sidebarGrip);
    columnsLayout->addWidget(m_sidebarClip, 0);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 16, 24, 16);
    mainLayout->setSpacing(16);
    mainLayout->addLayout(columnsLayout, 1);

    // ---- Button flash timers ----
    watchSaveBtn_timer = new QTimer(this);
    watchInfoBtn_timer = new QTimer(this);
    startStopBtn_timer = new QTimer(this);
    watchSaveBtn_timer->setSingleShot(true);
    watchInfoBtn_timer->setSingleShot(true);
    startStopBtn_timer->setSingleShot(true);
    connect(watchSaveBtn_timer, &QTimer::timeout, this, &PlotMenu::watchSaveBtnTimerExpire);
    connect(watchInfoBtn_timer, &QTimer::timeout, this, &PlotMenu::watchInfoBtnTimerExpire);
    connect(startStopBtn_timer, &QTimer::timeout, this, &PlotMenu::startStopBtnTimerExpire);

    // ---- 30 fps redraw timer ----
    m_redrawTimer = new QTimer(this);
    m_redrawTimer->setInterval(PLOTMENU_REDRAW_INTERVAL_MS);
    connect(m_redrawTimer, &QTimer::timeout, this, &PlotMenu::onRedrawTimer);

    // ---- View refresh after drag/zoom, once for many steps ----
    m_viewTimer = new QTimer(this);
    m_viewTimer->setSingleShot(true);
    m_viewTimer->setInterval(15);
    connect(m_viewTimer, &QTimer::timeout, this, &PlotMenu::refreshView);

    // ---- Recording: rows reach the disk every second ----
    m_recordTimer = new QTimer(this);
    m_recordTimer->setInterval(1000);
    connect(m_recordTimer, &QTimer::timeout, this, [this]()
    {
        if (!m_recorder.flush())
        {
            stopRecording(m_recorder.errorString());
            return;
        }
        updateRecordIndicator();
    });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Destructor
*/
////////////////////////////////////////////////////////////////////////////////
PlotMenu::~PlotMenu()
{
    closePopOuts();
    delete ui;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Number of channels currently in the watch list
*/
////////////////////////////////////////////////////////////////////////////////
const int PlotMenu::getWatchChannelCount()
{
    return watchParams.count();
}

////////////////////////////////////////////////////////////////////////////////
// Panel initialisation
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Initialise one QCustomPlot panel and register its event handlers.
*
* @param[in]    panelIdx  - Panel index (0 … k_maxPanels-1)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::initPanel(int panelIdx)
{
    QCustomPlot *plot = new QCustomPlot(m_plotArea);
    plot->setMouseTracking(true);
    plot->setAntialiasedElements(QCP::aeAll);
    plot->setFocusPolicy(Qt::StrongFocus);   // needed to receive F-key events via eventFilter

    // Draw graph lines segment by segment. Qt strokes a 2 px polyline as one
    // path, which gets very slow with many points (16 channels of 6000
    // samples in one plot: 750 ms instead of 50 ms per frame).
    plot->setPlottingHint(QCP::phFastPolylines, true);

    m_panels[panelIdx].plot         = plot;
    m_panels[panelIdx].active       = false;
    m_panels[panelIdx].autoYScale   = true;
    m_panels[panelIdx].yMin         = -3.0f;
    m_panels[panelIdx].yMax         =  3.0f;
    m_panels[panelIdx].crosshairLine = nullptr;

    applyPanelStyle(panelIdx);

    // X axis: stream time, s; from 10 minutes on clock time (updateTimeAxis)
    if (!m_secondsTicker)
    {
        m_secondsTicker = QSharedPointer<QCPAxisTicker>(new QCPAxisTicker);
        m_clockTicker   = QSharedPointer<QCPAxisTickerTime>(new QCPAxisTickerTime);
    }
    plot->xAxis->setTicker(m_secondsTicker);
    plot->xAxis->setLabel("Time (s)");
    plot->xAxis->setNumberFormat("f");
    plot->xAxis->setNumberPrecision(1);
    plot->xAxis->setRange(0.0, windowS);
    plot->yAxis->setRange(-3.0, 3.0);

    // Drag and zoom, also while streaming (the wheel while following: eventFilter)
    plot->setInteraction(QCP::iRangeDrag, true);
    plot->setInteraction(QCP::iRangeZoom, true);
    plot->axisRect()->setRangeDrag(Qt::Horizontal | Qt::Vertical);
    plot->axisRect()->setRangeZoom(Qt::Horizontal | Qt::Vertical);

    // Crosshair vertical line
    QCPItemLine *line = new QCPItemLine(plot);
    QPen chPen(QColor(180, 180, 180));
    chPen.setStyle(Qt::DashLine);
    line->setPen(chPen);
    line->start->setType(QCPItemPosition::ptPlotCoords);
    line->start->setAxes(plot->xAxis, plot->yAxis);
    line->end->setType(QCPItemPosition::ptPlotCoords);
    line->end->setAxes(plot->xAxis, plot->yAxis);
    line->setVisible(false);
    line->setClipToAxisRect(true);
    m_panels[panelIdx].crosshairLine = line;

    // X-axis time label — appears just below the data area at the crosshair position
    QCPItemText *xLabel = new QCPItemText(plot);
    xLabel->setPositionAlignment(Qt::AlignBottom | Qt::AlignHCenter);
    xLabel->position->setType(QCPItemPosition::ptPlotCoords);
    xLabel->position->setAxes(plot->xAxis, plot->yAxis);
    xLabel->setFont(QFont(GUICOMMON_FONT_FAMILY, 8));
    xLabel->setColor(QColor(0xcc, 0xcc, 0xcc));
    xLabel->setBrush(QBrush(QColor(0x2a, 0x2a, 0x2a, 210)));
    xLabel->setPen(QPen(QColor(0x55, 0x55, 0x55)));
    xLabel->setPadding(QMargins(4, 1, 4, 1));
    xLabel->setVisible(false);
    xLabel->setClipToAxisRect(false);
    m_panels[panelIdx].crosshairXLabel = xLabel;

    // ---- C2 cursor — same style as C1 ----
    QCPItemLine *c2Line = new QCPItemLine(plot);
    c2Line->setPen(chPen);
    c2Line->start->setType(QCPItemPosition::ptPlotCoords);
    c2Line->start->setAxes(plot->xAxis, plot->yAxis);
    c2Line->end->setType(QCPItemPosition::ptPlotCoords);
    c2Line->end->setAxes(plot->xAxis, plot->yAxis);
    c2Line->setVisible(false);
    c2Line->setClipToAxisRect(true);
    m_panels[panelIdx].c2Line = c2Line;

    QCPItemText *c2XLabel = new QCPItemText(plot);
    c2XLabel->setPositionAlignment(Qt::AlignBottom | Qt::AlignHCenter);
    c2XLabel->position->setType(QCPItemPosition::ptPlotCoords);
    c2XLabel->position->setAxes(plot->xAxis, plot->yAxis);
    c2XLabel->setFont(QFont(GUICOMMON_FONT_FAMILY, 8));
    c2XLabel->setColor(QColor(0xcc, 0xcc, 0xcc));
    c2XLabel->setBrush(QBrush(QColor(0x2a, 0x2a, 0x2a, 210)));
    c2XLabel->setPen(QPen(QColor(0x55, 0x55, 0x55)));
    c2XLabel->setPadding(QMargins(4, 1, 4, 1));
    c2XLabel->setVisible(false);
    c2XLabel->setClipToAxisRect(false);
    m_panels[panelIdx].c2XLabel = c2XLabel;

    // ---- Shaded region between C1 and C2 ----
    QCPItemRect *shadedArea = new QCPItemRect(plot);
    shadedArea->topLeft->setType(QCPItemPosition::ptPlotCoords);
    shadedArea->topLeft->setAxes(plot->xAxis, plot->yAxis);
    shadedArea->bottomRight->setType(QCPItemPosition::ptPlotCoords);
    shadedArea->bottomRight->setAxes(plot->xAxis, plot->yAxis);
    shadedArea->setBrush(QBrush(QColor(160, 160, 175, 40)));
    shadedArea->setPen(Qt::NoPen);
    shadedArea->setVisible(false);
    shadedArea->setClipToAxisRect(true);
    m_panels[panelIdx].c2ShadedArea = shadedArea;

    // ---- ΔT/ΔY delta annotation (top-left of axis rect, first channel only) ----
    QCPItemText *deltaLabel = new QCPItemText(plot);
    deltaLabel->setPositionAlignment(Qt::AlignLeft | Qt::AlignTop);
    deltaLabel->position->setType(QCPItemPosition::ptAxisRectRatio);
    deltaLabel->position->setCoords(0.01, 0.05);
    deltaLabel->setFont(QFont(GUICOMMON_FONT_FAMILY, 8));
    deltaLabel->setColor(QColor(0xcc, 0xcc, 0xcc));
    deltaLabel->setBrush(QBrush(QColor(0x2a, 0x2a, 0x2a, 210)));
    deltaLabel->setPen(QPen(QColor(0x55, 0x55, 0x55)));
    deltaLabel->setPadding(QMargins(4, 2, 4, 2));
    deltaLabel->setTextAlignment(Qt::AlignLeft);
    deltaLabel->setVisible(false);
    deltaLabel->setClipToAxisRect(false);
    m_panels[panelIdx].deltaLabel = deltaLabel;

    // Small plot-number title overlaid in the top-left corner.
    // Uses ptAxisRectRatio so it stays in the corner on resize without
    // consuming any extra vertical space in the layout.
    QCPItemText *panelTitle = new QCPItemText(plot);
    panelTitle->setPositionAlignment(Qt::AlignLeft | Qt::AlignTop);
    panelTitle->position->setType(QCPItemPosition::ptAxisRectRatio);
    panelTitle->position->setCoords(0.01, 0.01);
    panelTitle->setText(QString("Plot %1").arg(panelIdx + 1));
    panelTitle->setFont(QFont(GUICOMMON_FONT_FAMILY, 7));
    panelTitle->setColor(QColor(0x88, 0x88, 0x88));
    panelTitle->setPadding(QMargins(2, 2, 2, 2));
    panelTitle->setClipToAxisRect(false);

    // Mouse events — capture panel index in the lambda
    connect(plot, &QCustomPlot::mouseMove,
            [this, panelIdx](QMouseEvent *e){ onPanelMouseMove(panelIdx, e); });
    connect(plot, &QCustomPlot::mousePress,
            [this, panelIdx](QMouseEvent *e){ onPanelMousePress(panelIdx, e); });
    plot->installEventFilter(this);

    // X-axis sync: when this panel's X range changes, mirror it to all other active panels
    connect(plot->xAxis, QOverload<const QCPRange&>::of(&QCPAxis::rangeChanged),
            [this, panelIdx](const QCPRange &newRange)
            {
                if (m_syncingAxes) return;
                m_syncingAxes = true;
                for (int p = 0; p < k_maxPanels; p++)
                {
                    if (p == panelIdx || !m_panels[p].active || !m_panels[p].plot) continue;
                    m_panels[p].plot->xAxis->setRange(newRange);
                    m_panels[p].plot->replot(QCustomPlot::rpQueuedReplot);
                }
                m_syncingAxes = false;

                // Dragged or zoomed by the user (code sets ranges with m_syncingAxes)
                onViewRangeChanged(newRange);
            });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Apply VSCode Dark+ theme to one panel.
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::applyPanelStyle(int panelIdx)
{
    QCustomPlot *plot = m_panels[panelIdx].plot;
    if (!plot) return;

    plot->setBackground(QBrush(QColor(0x1e, 0x1e, 0x1e)));
    plot->axisRect()->setBackground(QBrush(QColor(0x1e, 0x1e, 0x1e)));

    auto styleAxis = [](QCPAxis *ax) {
        const QColor fg  (0xcc, 0xcc, 0xcc);
        const QColor grid(0x35, 0x35, 0x35);
        ax->setBasePen   (QPen(fg));
        ax->setTickPen   (QPen(fg));
        ax->setSubTickPen(QPen(fg));
        ax->setTickLabelColor(fg);
        ax->setLabelColor    (fg);
        ax->grid()->setPen(QPen(grid, 1, Qt::DotLine));
        ax->grid()->setSubGridVisible(false);
        ax->grid()->setZeroLinePen(QPen(QColor(0x55, 0x55, 0x55)));
        ax->setTickLabelFont(QFont(GUICOMMON_FONT_FAMILY, 9));
        ax->setLabelFont    (QFont(GUICOMMON_FONT_FAMILY, 9));
    };
    styleAxis(plot->xAxis);
    styleAxis(plot->yAxis);

    plot->legend->setVisible(true);
    plot->legend->setBrush(QBrush(QColor(0x2a, 0x2a, 0x2a, 210)));
    plot->legend->setBorderPen(QPen(QColor(0x50, 0x50, 0x50)));
    plot->legend->setTextColor(QColor(0xcc, 0xcc, 0xcc));
    plot->legend->setFont(QFont(GUICOMMON_FONT_FAMILY, 9));
    plot->axisRect()->insetLayout()->setInsetAlignment(0, Qt::AlignTop | Qt::AlignRight);
}

////////////////////////////////////////////////////////////////////////////////
// Channel / graph management
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Create or remove the QCPGraph for one channel based on its current
*           panelIdx.  Old graph (if any) must already have been removed from
*           its panel before this is called.
*
* @param[in]    channelIdx  - Index into m_channels / watchParams
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::rebuildChannelGraph(int channelIdx)
{
    if (channelIdx < 0 || channelIdx >= m_channels.size()
            || channelIdx >= watchParams.size())
        return;

    ChannelData &ch = m_channels[channelIdx];

    // New or moved graph gets its data with the next refresh
    m_drawnSampleCnt = -1;
    scheduleViewRefresh();

    // Unassigned or inactive panel → no graph needed
    const int p = ch.panelIdx;
    if (p < 0 || p >= k_maxPanels || !m_panels[p].active || !m_panels[p].plot)
    {
        ch.graph = nullptr;
        return;
    }

    QCustomPlot *plot = m_panels[p].plot;

    // Guard: if a stale graph pointer survived, remove it before adding a new one.
    // Without this, the old graph stays in the plot/legend as an orphan.
    if (ch.graph)
    {
        if (ch.graph->parentPlot())
            ch.graph->parentPlot()->removeGraph(ch.graph);
        ch.graph = nullptr;
    }

    ch.graph = plot->addGraph();

    QString name = watchParams[channelIdx].getName();
    if (!watchParams[channelIdx].getUnit().isEmpty())
        name += " [" + watchParams[channelIdx].getUnit() + "]";
    ch.graph->setName(name);

    applyChannelStyle(channelIdx);

    updatePanelYLabel(p);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Give a channel's graph its colour, opacity, line style and
*           sample points
*
* @param[in]    channelIdx  - Index into m_channels
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::applyChannelStyle(int channelIdx)
{
    if (channelIdx < 0 || channelIdx >= m_channels.size())
        return;

    ChannelData &ch = m_channels[channelIdx];
    if (!ch.graph)
        return;

    QColor color = ch.color;
    color.setAlphaF(ch.opacity / 100.0);

    const int lineWidth = (LineStyle::ThickSolid == ch.lineStyle) ? 4 : 2;

    QPen pen(color);
    pen.setWidth(lineWidth);
    pen.setStyle(LineStyle::Dashed == ch.lineStyle ? Qt::DashLine : Qt::SolidLine);
    ch.graph->setPen(pen);

    ch.graph->setScatterStyle(pointsStyle(color, lineWidth, ch.showPoints));

    const int p = ch.panelIdx;

    if (p >= 0 && p < k_maxPanels && m_panels[p].active && m_panels[p].plot)
        m_panels[p].plot->replot(QCustomPlot::rpQueuedReplot);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Colour button of a watch channel: popup with the signal style
*
*           Colour (colour dialog), opacity, line style and sample points,
*           applied while they change. The opacity lets a noisy signal stay
*           behind another.
*
* @param[in]    channelIdx  - Index into m_channels
* @param[in]    swatch      - Colour button of the channel's table row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::openChannelStyle(int channelIdx, QPushButton *swatch)
{
    if (channelIdx < 0 || channelIdx >= m_channels.size())
        return;

    const QString name = (channelIdx < watchParams.size()) ? watchParams[channelIdx].getName() : QString();
    SettingsPopup *popup = new SettingsPopup(name.isEmpty() ? "Signal style" : name, window());
    QWidget       *card  = popup->card();

    // ---- Colour: the colour dialog ----
    QPushButton *colorBtn = new QPushButton("Change...", card);
    colorBtn->setProperty("secondary", true);

    // ---- Opacity ----
    QSlider *opacity = new QSlider(Qt::Horizontal, card);
    opacity->setRange(10, 100);
    opacity->setSingleStep(5);
    opacity->setPageStep(10);
    opacity->setValue(m_channels[channelIdx].opacity);
    opacity->setMinimumWidth(140);

    QLabel *opacityValue = new QLabel(QString("%1 %").arg(opacity->value()), card);
    opacityValue->setMinimumWidth(opacityValue->fontMetrics().horizontalAdvance("100 %") + 4);
    opacityValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    QWidget     *opacityRow = new QWidget(card);
    QHBoxLayout *opacityLay = new QHBoxLayout(opacityRow);
    opacityLay->setContentsMargins(0, 0, 0, 0);
    opacityLay->setSpacing(8);
    opacityLay->addWidget(opacity, 1);
    opacityLay->addWidget(opacityValue);

    // ---- Line style: segment toggle ----
    QWidget      *lineRow   = new QWidget(card);
    QHBoxLayout  *lineLay   = new QHBoxLayout(lineRow);
    QButtonGroup *lineGroup = new QButtonGroup(popup);
    lineLay->setContentsMargins(0, 0, 0, 0);
    lineLay->setSpacing(0);

    const struct { const char *text; LineStyle style; const char *segment; } lines[] =
    {
        { "Solid",       LineStyle::Solid,      "first"  },
        { "Thick solid", LineStyle::ThickSolid, "middle" },
        { "Dashed",      LineStyle::Dashed,     "last"   },
    };
    for (const auto &line : lines)
    {
        QPushButton *btn = new QPushButton(line.text, lineRow);
        btn->setCheckable(true);
        btn->setProperty("segment", line.segment);
        btn->setChecked(m_channels[channelIdx].lineStyle == line.style);
        lineGroup->addButton(btn, static_cast<int>(line.style));
        lineLay->addWidget(btn);
    }
    lineLay->addStretch(1);

    // ---- Sample points ----
    ToggleSwitch *points = new ToggleSwitch("Show sample points", card);
    points->setChecked(m_channels[channelIdx].showPoints);

    popup->addRow("Colour",  colorBtn);
    popup->addRow("Opacity", opacityRow);
    popup->addRow("Line",    lineRow);
    popup->addRow("Points",  points);

    // Swatch shows the result once the popup is gone (setStyleSheet re-polishes)
    QPointer<QPushButton> swatchPtr(swatch);
    auto updateSwatch = [this, channelIdx, swatchPtr]()
    {
        if (swatchPtr && channelIdx < m_channels.size())
            swatchPtr->setStyleSheet(swatchStyle(m_channels[channelIdx].color, m_channels[channelIdx].opacity));
    };
    connect(popup, &QObject::destroyed, this, updateSwatch);

    connect(opacity, &QSlider::valueChanged, this, [this, channelIdx, opacityValue](int value)
    {
        if (channelIdx >= m_channels.size()) return;
        m_channels[channelIdx].opacity = value;
        opacityValue->setText(QString("%1 %").arg(value));
        applyChannelStyle(channelIdx);
    });

    connect(lineGroup, &QButtonGroup::idClicked, this, [this, channelIdx](int id)
    {
        if (channelIdx >= m_channels.size()) return;
        m_channels[channelIdx].lineStyle = static_cast<LineStyle>(id);
        applyChannelStyle(channelIdx);
    });

    // The graph data depends on it (NaN gaps are left out with points), so
    // it is rebuilt before the queued replot draws the points
    connect(points, &QCheckBox::toggled, this, [this, channelIdx](bool checked)
    {
        if (channelIdx >= m_channels.size()) return;
        m_channels[channelIdx].showPoints = checked;
        applyChannelStyle(channelIdx);
        refreshView();
    });

    // The colour dialog is a window of its own: the popup closes first
    connect(colorBtn, &QPushButton::clicked, this, [this, channelIdx, popup, updateSwatch]()
    {
        popup->close();
        if (channelIdx >= m_channels.size()) return;

        const QColor chosen = QColorDialog::getColor(m_channels[channelIdx].color, this, "Signal Colour");
        if (!chosen.isValid() || channelIdx >= m_channels.size()) return;

        m_channels[channelIdx].color = chosen;
        applyChannelStyle(channelIdx);
        updateSwatch();
    });

    popup->showAt(swatch);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Recreate crosshair text labels for one panel.
*           One label per channel currently assigned to that panel.
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::rebuildPanelCrosshair(int panelIdx)
{
    if (panelIdx < 0 || panelIdx >= k_maxPanels || !m_panels[panelIdx].plot)
        return;

    PanelState &panel = m_panels[panelIdx];

    for (auto *t : panel.crosshairTexts)
        panel.plot->removeItem(t);
    panel.crosshairTexts.clear();

    for (auto *t : panel.c2Texts)
        panel.plot->removeItem(t);
    panel.c2Texts.clear();

    for (auto *c : panel.c1Circles)
        panel.plot->removeItem(c);
    panel.c1Circles.clear();

    for (auto *c : panel.c2Circles)
        panel.plot->removeItem(c);
    panel.c2Circles.clear();

    for (int i = 0; i < m_channels.size() && i < watchParams.size(); i++)
    {
        if (m_channels[i].panelIdx != panelIdx)
            continue;

        // C1 value label
        QCPItemText *label = new QCPItemText(panel.plot);
        label->setPositionAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->position->setType(QCPItemPosition::ptPlotCoords);
        label->position->setAxes(panel.plot->xAxis, panel.plot->yAxis);
        label->setFont(QFont(GUICOMMON_FONT_FAMILY, 9));
        label->setColor(m_channels[i].color);
        label->setPadding(QMargins(3, 2, 3, 2));
        label->setBrush(QBrush(QColor(0x1e, 0x1e, 0x1e, 200)));
        label->setPen(QPen(m_channels[i].color.darker(150)));
        label->setVisible(false);
        panel.crosshairTexts.append(label);

        // C2 value label (identical style, hidden when C2 is active — delta boxes used instead)
        QCPItemText *c2label = new QCPItemText(panel.plot);
        c2label->setPositionAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        c2label->position->setType(QCPItemPosition::ptPlotCoords);
        c2label->position->setAxes(panel.plot->xAxis, panel.plot->yAxis);
        c2label->setFont(QFont(GUICOMMON_FONT_FAMILY, 9));
        c2label->setColor(m_channels[i].color);
        c2label->setPadding(QMargins(3, 2, 3, 2));
        c2label->setBrush(QBrush(QColor(0x1e, 0x1e, 0x1e, 200)));
        c2label->setPen(QPen(m_channels[i].color.darker(150)));
        c2label->setVisible(false);
        panel.c2Texts.append(c2label);

        // C1 intersection circle
        QCPItemEllipse *c1circ = new QCPItemEllipse(panel.plot);
        c1circ->topLeft->setType(QCPItemPosition::ptPlotCoords);
        c1circ->topLeft->setAxes(panel.plot->xAxis, panel.plot->yAxis);
        c1circ->bottomRight->setType(QCPItemPosition::ptPlotCoords);
        c1circ->bottomRight->setAxes(panel.plot->xAxis, panel.plot->yAxis);
        c1circ->setBrush(QBrush(QColor(180, 180, 180)));
        c1circ->setPen(QPen(QColor(120, 120, 120)));
        c1circ->setVisible(false);
        panel.c1Circles.append(c1circ);

        // C2 intersection circle (same style)
        QCPItemEllipse *c2circ = new QCPItemEllipse(panel.plot);
        c2circ->topLeft->setType(QCPItemPosition::ptPlotCoords);
        c2circ->topLeft->setAxes(panel.plot->xAxis, panel.plot->yAxis);
        c2circ->bottomRight->setType(QCPItemPosition::ptPlotCoords);
        c2circ->bottomRight->setAxes(panel.plot->xAxis, panel.plot->yAxis);
        c2circ->setBrush(QBrush(QColor(180, 180, 180)));
        c2circ->setPen(QPen(QColor(120, 120, 120)));
        c2circ->setVisible(false);
        panel.c2Circles.append(c2circ);
    }

    // If C2 was active on this panel, reset frozen state — channel layout changed
    if (m_c1FrozenPanel == panelIdx)
        m_c1FrozenPanel = -1;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Rebuild all QCPGraphs from scratch.  Called when the channel list
*           changes (channel added / watch_info re-loaded).
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateChartSetup()
{
    const bool wasRunning = plotRunning;
    plotRunning = false;

    // Clear all graphs from every panel
    for (int p = 0; p < k_maxPanels; p++)
    {
        if (m_panels[p].plot)
            m_panels[p].plot->clearGraphs();
    }

    m_channels.resize(watchParams.size());

    for (int i = 0; i < watchParams.size(); i++)
    {
        m_channels[i].graph = nullptr;   // cleared by clearGraphs above
        rebuildChannelGraph(i);
    }

    for (int p = 0; p < k_maxPanels; p++)
        rebuildPanelCrosshair(p);

    plotRunning = wasRunning;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Clear all channel data and reset every active panel to initial state.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::clearChart()
{
    // Reset C2 frozen state before clearing data
    m_c1FrozenPanel = -1;

    for (auto &ch : m_channels)
    {
        ch.dataX.clear();
        ch.dataY.clear();
    }

    // A running recording stays viewable and its time goes on; else the
    // time starts at 0 again
    if (!m_recorder.isActive())
    {
        dropHistory();
        resetTimeBase();
    }

    sampleCnt   = 0;
    m_following = true;
    m_viewSpan  = windowS;

    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].plot || !m_panels[p].active) continue;

        for (int g = 0; g < m_panels[p].plot->graphCount(); g++)
            m_panels[p].plot->graph(g)->data()->clear();

        if (m_panels[p].crosshairLine)
            m_panels[p].crosshairLine->setVisible(false);
        for (auto *t : m_panels[p].crosshairTexts)
            t->setVisible(false);

        // Hide C2 items
        if (m_panels[p].c2Line)   m_panels[p].c2Line->setVisible(false);
        if (m_panels[p].c2XLabel)     m_panels[p].c2XLabel->setVisible(false);
        if (m_panels[p].deltaLabel)   m_panels[p].deltaLabel->setVisible(false);
        if (m_panels[p].c2ShadedArea) m_panels[p].c2ShadedArea->setVisible(false);
        for (auto *t : m_panels[p].c2Texts)   t->setVisible(false);
        for (auto *c : m_panels[p].c1Circles) c->setVisible(false);
        for (auto *c : m_panels[p].c2Circles) c->setVisible(false);

        m_panels[p].plot->yAxis->setRange(-3.0, 3.0);
    }

    // Last window (from 0 after a reset), also repaints
    const double hi = std::max(m_lastT, static_cast<double>(windowS));
    setViewRange(hi - windowS, hi);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Update Y axis of one panel (auto-scale or manual).
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updatePanelYAxis(int panelIdx)
{
    if (panelIdx < 0 || panelIdx >= k_maxPanels) return;

    PanelState &panel = m_panels[panelIdx];
    if (!panel.plot) return;

    if (panel.autoYScale)
    {
        const double xMin = panel.plot->xAxis->range().lower;
        const double xMax = panel.plot->xAxis->range().upper;

        double minY =  std::numeric_limits<double>::infinity();
        double maxY = -std::numeric_limits<double>::infinity();

        for (int i = 0; i < m_channels.size(); i++)
        {
            if (m_channels[i].panelIdx != panelIdx) continue;
            if (!m_channels[i].graph || !m_channels[i].graph->visible()) continue;

            // The shown points (live buffer or recording) in the visible span
            const QSharedPointer<QCPGraphDataContainer> data = m_channels[i].graph->data();
            for (auto it = data->findBegin(xMin, false), end = data->findEnd(xMax, false); it != end; ++it)
            {
                if (std::isnan(it->value)) continue;
                minY = std::min(minY, it->value);
                maxY = std::max(maxY, it->value);
            }
        }

        if (!std::isfinite(minY) || !std::isfinite(maxY) || minY > maxY)
        {
            minY = -1.0; maxY = 1.0;
        }

        const double pad = (maxY - minY) * 0.04;
        double niceMin, niceMax, step;
        computeNiceAxis(minY - pad, maxY + pad, 6, niceMin, niceMax, step);

        panel.plot->yAxis->setRange(niceMin, niceMax);

        int ticks = static_cast<int>(std::round((niceMax - niceMin) / step)) + 1;
        ticks = std::clamp(ticks, 2, 10);
        panel.plot->yAxis->ticker()->setTickCount(ticks);

        const QString fmt = formatForStep(step);
        bool ok = false;
        const int prec = fmt.mid(2, 1).toInt(&ok);
        panel.plot->yAxis->setNumberFormat("f");
        panel.plot->yAxis->setNumberPrecision(ok ? prec : 3);
    }
    else
    {
        panel.plot->yAxis->setRange(static_cast<double>(panel.yMin),
                                    static_cast<double>(panel.yMax));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Hide crosshair line and all labels for one panel.
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::hidePanelCrosshair(int panelIdx)
{
    if (panelIdx < 0 || panelIdx >= k_maxPanels) return;

    PanelState &panel = m_panels[panelIdx];

    if (panel.crosshairLine)   panel.crosshairLine->setVisible(false);
    if (panel.crosshairXLabel) panel.crosshairXLabel->setVisible(false);
    for (auto *t : panel.crosshairTexts) t->setVisible(false);

    // Also reset and hide C2 if it was frozen on this panel
    if (m_c1FrozenPanel == panelIdx)
        m_c1FrozenPanel = -1;

    if (panel.c2Line)       panel.c2Line->setVisible(false);
    if (panel.c2XLabel)     panel.c2XLabel->setVisible(false);
    if (panel.deltaLabel)   panel.deltaLabel->setVisible(false);
    if (panel.c2ShadedArea) panel.c2ShadedArea->setVisible(false);
    for (auto *t : panel.c2Texts)   t->setVisible(false);
    for (auto *c : panel.c1Circles) c->setVisible(false);
    for (auto *c : panel.c2Circles) c->setVisible(false);

    if (panel.plot && panel.active)
        panel.plot->replot(QCustomPlot::rpQueuedReplot);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Hide only the C2 cursor items for one panel without touching C1
*
*           Called when the mouse leaves a panel with a frozen C1, or when
*           Shift is released (C1 starts tracking again).
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::hideC2Cursor(int panelIdx)
{
    if (panelIdx < 0 || panelIdx >= k_maxPanels) return;

    PanelState &panel = m_panels[panelIdx];

    if (panel.c2Line)       panel.c2Line->setVisible(false);
    if (panel.c2XLabel)     panel.c2XLabel->setVisible(false);
    if (panel.deltaLabel)   panel.deltaLabel->setVisible(false);
    if (panel.c2ShadedArea) panel.c2ShadedArea->setVisible(false);
    for (auto *t : panel.c2Texts)   t->setVisible(false);
    for (auto *c : panel.c1Circles) c->setVisible(false);
    for (auto *c : panel.c2Circles) c->setVisible(false);

    if (panel.plot && panel.active)
        panel.plot->replot(QCustomPlot::rpQueuedReplot);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Interpolate the Y value of a channel at a given absolute time
*
*           Uses linear interpolation between the two nearest shown points.
*           Returns qQNaN() when the channel has no data or the requested
*           position falls on a NaN sample (gap).
*
* @param[in]    channelIdx  - Index into m_channels
* @param[in]    xAbs        - Absolute time in seconds
* @return       Interpolated Y value, or qQNaN() if unavailable
*/
////////////////////////////////////////////////////////////////////////////////
double PlotMenu::interpolateChannelY(int channelIdx, double xAbs) const
{
    if (channelIdx < 0 || channelIdx >= m_channels.size() || !m_channels[channelIdx].graph)
        return qQNaN();

    // The shown points: samples, or min/max per pixel of a long span
    const QSharedPointer<QCPGraphDataContainer> data = m_channels[channelIdx].graph->data();
    if (data->isEmpty())
        return qQNaN();

    const auto hi = data->findEnd(xAbs, false);    // first point after xAbs
    if (hi == data->constBegin())
        return qQNaN();

    const auto lo = hi - 1;
    if (std::isnan(lo->value))
        return qQNaN();

    if (hi != data->constEnd() && !std::isnan(hi->value) && !qFuzzyCompare(lo->key, hi->key))
    {
        const double t = (xAbs - lo->key) / (hi->key - lo->key);
        return lo->value + t * (hi->value - lo->value);
    }

    return lo->value;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Compute and display the ΔT / ΔY delta annotation for a panel
*
*           Builds a multi-line text with ΔT on the first line followed by one
*           ΔY line per channel assigned to the panel.  The annotation is
*           placed in the top-left corner of the axis rect.
*
* @param[in]    panelIdx  - Panel index
* @param[in]    c2XAbs    - Absolute time of the C2 cursor (seconds)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateDeltaLabel(int panelIdx, double c2Pos)
{
    PanelState &panel = m_panels[panelIdx];
    if (!panel.deltaLabel) return;

    // Find the first channel assigned to this panel
    int firstCh = -1;
    for (int i = 0; i < m_channels.size() && i < watchParams.size(); i++)
    {
        if (m_channels[i].panelIdx == panelIdx) { firstCh = i; break; }
    }
    if (firstCh < 0) return;

    const QString unit = watchParams[firstCh].getUnit();

    auto fmtY = [&](double v) -> QString {
        return std::isnan(v) ? QStringLiteral("---")
               : (unit.isEmpty() ? QString::number(v, 'f', 3)
                                 : QStringLiteral("%1 %2").arg(v, 0, 'f', 3).arg(unit));
    };

    QString text;

    if (m_cursorMode == CursorMode::Horizontal)
    {
        // c2Pos = C2 cursor Y value; m_c1FrozenY = frozen C1 Y value
        const double  deltaY = c2Pos - m_c1FrozenY;
        const QString sign   = (deltaY >= 0.0) ? "+" : "";
        const QString dyStr  = unit.isEmpty()
                               ? QStringLiteral("%1%2").arg(sign).arg(deltaY, 0, 'f', 3)
                               : QStringLiteral("%1%2 %3").arg(sign).arg(deltaY, 0, 'f', 3).arg(unit);

        text += QStringLiteral("y1: %1\n").arg(fmtY(m_c1FrozenY));
        text += QStringLiteral("y2: %1\n").arg(fmtY(c2Pos));
        text += QStringLiteral("ΔY: %1").arg(dyStr);
    }
    else
    {
        // Vertical mode — c2Pos = c2XAbs
        const double  c1T    = m_c1FrozenX;
        const double  c2T    = c2Pos;
        const double  deltaT = c2T - c1T;
        const QString dtSign = (deltaT >= 0.0) ? "+" : "";

        const double yC1 = interpolateChannelY(firstCh, m_c1FrozenXAbs);
        const double yC2 = interpolateChannelY(firstCh, c2Pos);

        text += QStringLiteral("t1: %1 s  y1: %2\n").arg(c1T, 0, 'f', 3).arg(fmtY(yC1));
        text += QStringLiteral("t2: %1 s  y2: %2\n").arg(c2T, 0, 'f', 3).arg(fmtY(yC2));
        text += QStringLiteral("Δt: %1%2 s").arg(dtSign).arg(deltaT, 0, 'f', 3);

        if (!std::isnan(yC1) && !std::isnan(yC2))
        {
            const double  dY    = yC2 - yC1;
            const QString sign  = (dY >= 0.0) ? "+" : "";
            const QString dyStr = unit.isEmpty()
                                  ? QStringLiteral("%1%2").arg(sign).arg(dY, 0, 'f', 3)
                                  : QStringLiteral("%1%2 %3").arg(sign).arg(dY, 0, 'f', 3).arg(unit);
            text += QStringLiteral("\nΔY: %1").arg(dyStr);
        }
    }

    panel.deltaLabel->setText(text);
    panel.deltaLabel->setVisible(true);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Rendering for streaming or for a still view
*
*           Drag and zoom work in both. Anti-aliasing only when stopped:
*           large CPU saving during live streaming.
*
* @param[in]    live    - True while streaming
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setPlotLiveMode(bool live)
{
    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].plot) continue;
        m_panels[p].plot->setAntialiasedElements(live ? QCP::aeNone : QCP::aeAll);
    }

    if (m_followBtn) m_followBtn->setEnabled(live && !m_following);
}

////////////////////////////////////////////////////////////////////////////////
// Event handling
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Toggle cursor orientation between Vertical and Horizontal
*
*           Cancels any active C2 cursor, hides all cursor visuals on every
*           panel, then flips the cursor mode.  The new orientation takes
*           effect on the next mouse-move event over any plot.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::toggleCursorMode()
{
    if (m_c1FrozenPanel != -1)
    {
        hideC2Cursor(m_c1FrozenPanel);
        m_c1FrozenPanel = -1;
    }

    for (int p = 0; p < k_maxPanels; p++)
    {
        if (m_panels[p].active)
            hidePanelCrosshair(p);
    }

    m_cursorMode = (m_cursorMode == CursorMode::Vertical)
                   ? CursorMode::Horizontal
                   : CursorMode::Vertical;

    // Redraw the cursor immediately at the last known mouse position
    if (m_lastHoveredPanel >= 0)
    {
        const QPointF localPos(m_lastMousePanelPos);
        const QPointF globalPos = m_panels[m_lastHoveredPanel].plot->mapToGlobal(localPos);

        QMouseEvent synthEvent(QEvent::MouseMove, localPos, globalPos,
                               Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        onPanelMouseMove(m_lastHoveredPanel, &synthEvent);
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Event filter — hides crosshair when mouse leaves a panel.
*/
////////////////////////////////////////////////////////////////////////////////
bool PlotMenu::eventFilter(QObject *obj, QEvent *event)
{
    // Sidebar grip: drag left to widen the sidebar, right to narrow it
    if (obj == m_sidebarGrip)
    {
        const QEvent::Type type = event->type();
        if (type == QEvent::MouseButtonPress || type == QEvent::MouseMove || type == QEvent::MouseButtonRelease)
        {
            const QMouseEvent *me = static_cast<const QMouseEvent*>(event);
            const int x = qRound(me->globalPosition().x());

            if (type == QEvent::MouseButtonPress && me->button() == Qt::LeftButton
                && !m_sidebarCollapsed && m_sidebarAnim->state() != QAbstractAnimation::Running)
            {
                m_gripDragging   = true;
                m_gripStartX     = x;
                m_gripStartWidth = m_sidebarClip->width();
                return true;
            }
            if (m_gripDragging && type == QEvent::MouseMove)
            {
                m_sidebarWidth = qBound(PLOTMENU_SIDEBAR_WIDTH, m_gripStartWidth + m_gripStartX - x, sidebarMaxWidth());
                applySidebarWidth();
                return true;
            }
            if (m_gripDragging && type == QEvent::MouseButtonRelease && me->button() == Qt::LeftButton)
            {
                m_gripDragging = false;
                return true;
            }
        }
        return false;
    }

    if (event->type() == QEvent::Enter)
    {
        for (int p = 0; p < k_maxPanels; p++)
        {
            if (obj == m_panels[p].plot)
            {
                m_panels[p].plot->setFocus();  // grab focus so F-key is delivered here
                break;
            }
        }
    }

    if (event->type() == QEvent::Leave)
    {
        for (int p = 0; p < k_maxPanels; p++)
        {
            if (obj == m_panels[p].plot)
            {
                if (m_c1FrozenPanel == p)
                    hideC2Cursor(p);      // C1 stays frozen/visible; only hide C2
                else
                    hidePanelCrosshair(p);
                m_lastHoveredPanel = -1;  // mouse left — no position to refresh
                break;
            }
        }
    }

    if (event->type() == QEvent::KeyPress)
    {
        const QKeyEvent *ke = static_cast<const QKeyEvent*>(event);
        if (ke->key() == Qt::Key_F && !plotRunning)
        {
            toggleCursorMode();
            return true;
        }
    }

    if (event->type() == QEvent::Wheel)
    {
        QWheelEvent *we = static_cast<QWheelEvent*>(event);

        // Following the stream: the wheel changes the shown time span, the
        // view keeps ending at the newest sample
        if (plotRunning && m_following)
        {
            for (int p = 0; p < k_maxPanels; p++)
            {
                if (obj != m_panels[p].plot) continue;

                const double steps = we->angleDelta().y() / 120.0;
                m_viewSpan = std::clamp(m_viewSpan * qPow(0.85, steps), 0.05, 1.0e7);
                m_drawnSampleCnt = -1;   // redraw with the next tick
                return true;
            }
        }

        if (we->modifiers() & Qt::ControlModifier)
        {
            for (int p = 0; p < k_maxPanels; p++)
            {
                if (obj == m_panels[p].plot && m_panels[p].active && m_panels[p].plot)
                {
                    QCustomPlot *plot    = m_panels[p].plot;
                    const double steps  = we->angleDelta().y() / 120.0;
                    const double factor = qPow(0.85, steps);
                    const double mouseX = plot->xAxis->pixelToCoord(we->position().x());
                    plot->xAxis->scaleRange(factor, mouseX);
                    for (int i = 0; i < k_maxPanels; i++)
                    {
                        if (m_panels[i].active && m_panels[i].plot)
                            updatePanelYAxis(i);
                    }
                    plot->replot(QCustomPlot::rpQueuedReplot);
                    return true;   // consumed — do not pass to QCustomPlot
                }
            }
        }
    }

    return QWidget::eventFilter(obj, event);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mouse-move on one panel — update crosshair and value labels.
*
* @param[in]    panelIdx  - Panel index
* @param[in]    event     - Mouse event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::onPanelMouseMove(int panelIdx, QMouseEvent *event)
{
    if (plotRunning) return;
    if (panelIdx < 0 || panelIdx >= k_maxPanels) return;

    PanelState &panel = m_panels[panelIdx];
    if (!panel.plot || !panel.active) return;

    // Always track last position so toggleCursorMode() can redraw immediately
    m_lastHoveredPanel  = panelIdx;
    m_lastMousePanelPos = event->pos();

    const bool shiftHeld = (event->modifiers() & Qt::ShiftModifier) != 0;

    const double xLo = panel.plot->xAxis->range().lower;
    const double xHi = panel.plot->xAxis->range().upper;
    const double yLo = panel.plot->yAxis->range().lower;
    const double yHi = panel.plot->yAxis->range().upper;

    // ---- C2 mode (Shift held) ----
    if (shiftHeld)
    {
        if (m_c1FrozenPanel == -1)
        {
            // Freeze C1 only if it is currently visible on this panel
            if (!panel.crosshairLine || !panel.crosshairLine->visible())
                return;

            m_c1FrozenPanel = panelIdx;

            if (m_cursorMode == CursorMode::Vertical)
            {
                m_c1FrozenX    = panel.crosshairLine->start->coords().x();
                m_c1FrozenXAbs = m_c1FrozenX;
            }
            else
            {
                m_c1FrozenY = panel.crosshairLine->start->coords().y();
            }

            // Hide C1 per-channel labels; switch to identifier text
            for (auto *t : panel.crosshairTexts) t->setVisible(false);
            for (auto *c : panel.c1Circles)      c->setVisible(false);
            if (panel.crosshairXLabel)
                panel.crosshairXLabel->setText("C1");
        }
        else if (m_c1FrozenPanel != panelIdx)
        {
            return; // C2 only tracks on the same panel as frozen C1
        }

        const QPoint pos    = event->pos();
        const QRect  axRect = panel.plot->axisRect()->rect();

        if (!axRect.contains(pos))
        {
            hideC2Cursor(panelIdx);
            return;
        }

        // Per-channel intersection labels always hidden in C2 mode
        for (auto *t : panel.c2Texts) t->setVisible(false);

        if (m_cursorMode == CursorMode::Vertical)
        {
            const double c2X    = panel.plot->xAxis->pixelToCoord(pos.x());
            const double c2XAbs = c2X;

            if (panel.c2Line)
            {
                panel.c2Line->start->setCoords(c2X, yLo);
                panel.c2Line->end->setCoords  (c2X, yHi);
                panel.c2Line->setVisible(true);
            }
            if (panel.c2XLabel)
            {
                panel.c2XLabel->setPositionAlignment(Qt::AlignBottom | Qt::AlignHCenter);
                panel.c2XLabel->position->setCoords(c2X, yHi);
                panel.c2XLabel->setText("C2");
                panel.c2XLabel->setVisible(true);
            }

            // Intersection circles (pixel-radius converted to plot coords each frame)
            {
                const int    axW   = panel.plot->axisRect()->width();
                const int    axH   = panel.plot->axisRect()->height();
                const double xSpan = xHi - xLo;
                const double ySpan = yHi - yLo;
                const double rx    = (axW > 0) ? (xSpan / axW) * 3.0 : 0.0;
                const double ry    = (axH > 0) ? (ySpan / axH) * 3.0 : 0.0;

                int ci = 0;
                for (int i = 0; i < m_channels.size() && i < watchParams.size(); i++)
                {
                    if (m_channels[i].panelIdx != panelIdx) continue;

                    if (ci < panel.c1Circles.size())
                    {
                        const double y1 = interpolateChannelY(i, m_c1FrozenXAbs);
                        if (!std::isnan(y1))
                        {
                            panel.c1Circles[ci]->topLeft->setCoords    (m_c1FrozenX - rx, y1 + ry);
                            panel.c1Circles[ci]->bottomRight->setCoords(m_c1FrozenX + rx, y1 - ry);
                            panel.c1Circles[ci]->setVisible(true);
                        }
                        else panel.c1Circles[ci]->setVisible(false);
                    }
                    if (ci < panel.c2Circles.size())
                    {
                        const double y2 = interpolateChannelY(i, c2XAbs);
                        if (!std::isnan(y2))
                        {
                            panel.c2Circles[ci]->topLeft->setCoords    (c2X - rx, y2 + ry);
                            panel.c2Circles[ci]->bottomRight->setCoords(c2X + rx, y2 - ry);
                            panel.c2Circles[ci]->setVisible(true);
                        }
                        else panel.c2Circles[ci]->setVisible(false);
                    }
                    ci++;
                }
            }

            // Vertical shaded area between C1 and C2
            if (panel.c2ShadedArea)
            {
                const double xMin = std::min(m_c1FrozenX, c2X);
                const double xMax = std::max(m_c1FrozenX, c2X);
                panel.c2ShadedArea->topLeft->setCoords    (xMin, yHi);
                panel.c2ShadedArea->bottomRight->setCoords(xMax, yLo);
                panel.c2ShadedArea->setVisible(true);
            }

            updateDeltaLabel(panelIdx, c2XAbs);
        }
        else // Horizontal cursor — C2 tracks mouse Y
        {
            const double c2Y = panel.plot->yAxis->pixelToCoord(pos.y());

            if (panel.c2Line)
            {
                panel.c2Line->start->setCoords(xLo, c2Y);
                panel.c2Line->end->setCoords  (xHi, c2Y);
                panel.c2Line->setVisible(true);
            }
            if (panel.c2XLabel)
            {
                panel.c2XLabel->setPositionAlignment(Qt::AlignRight | Qt::AlignVCenter);
                panel.c2XLabel->position->setCoords(xHi, c2Y);
                panel.c2XLabel->setText("C2");
                panel.c2XLabel->setVisible(true);
            }

            // No circles in horizontal mode
            for (auto *c : panel.c1Circles) c->setVisible(false);
            for (auto *c : panel.c2Circles) c->setVisible(false);

            // Horizontal shaded band between C1 and C2
            if (panel.c2ShadedArea)
            {
                const double yMin = std::min(m_c1FrozenY, c2Y);
                const double yMax = std::max(m_c1FrozenY, c2Y);
                panel.c2ShadedArea->topLeft->setCoords    (xLo, yMax);
                panel.c2ShadedArea->bottomRight->setCoords(xHi, yMin);
                panel.c2ShadedArea->setVisible(true);
            }

            updateDeltaLabel(panelIdx, c2Y);
        }

        panel.plot->replot(QCustomPlot::rpQueuedReplot);
        return;
    }

    // ---- C1 mode (Shift not held) ----
    if (m_c1FrozenPanel != -1)
    {
        hideC2Cursor(m_c1FrozenPanel);
        m_c1FrozenPanel = -1;
    }

    const QPoint pos    = event->pos();
    const QRect  axRect = panel.plot->axisRect()->rect();

    if (!axRect.contains(pos))
    {
        hidePanelCrosshair(panelIdx);
        return;
    }

    if (m_cursorMode == CursorMode::Vertical)
    {
        const double x    = panel.plot->xAxis->pixelToCoord(pos.x());
        const double xAbs = x;

        panel.crosshairLine->start->setCoords(x, yLo);
        panel.crosshairLine->end->setCoords  (x, yHi);
        panel.crosshairLine->setVisible(true);

        if (panel.crosshairXLabel)
        {
            panel.crosshairXLabel->setPositionAlignment(Qt::AlignBottom | Qt::AlignHCenter);
            panel.crosshairXLabel->position->setCoords(x, yHi);
            panel.crosshairXLabel->setText(timeText(x));
            panel.crosshairXLabel->setVisible(true);
        }

        int textIdx = 0;
        for (int i = 0; i < m_channels.size() && i < watchParams.size(); i++)
        {
            if (m_channels[i].panelIdx != panelIdx) continue;
            if (textIdx >= panel.crosshairTexts.size()) break;

            if (!m_channels[i].graph || !m_channels[i].graph->visible())
            {
                panel.crosshairTexts[textIdx]->setVisible(false);
                textIdx++;
                continue;
            }

            const double y = interpolateChannelY(i, xAbs);

            if (std::isnan(y))
            {
                panel.crosshairTexts[textIdx]->setVisible(false);
            }
            else
            {
                const QString unit  = watchParams[i].getUnit();
                const QString value = watchParams[i].formatValue(y);
                const QString label = unit.isEmpty() ? value : value + " " + unit;
                panel.crosshairTexts[textIdx]->position->setCoords(x, y);
                panel.crosshairTexts[textIdx]->setText(label);
                panel.crosshairTexts[textIdx]->setVisible(true);
            }
            textIdx++;
        }
    }
    else // Horizontal cursor — C1 tracks mouse Y
    {
        const double y = panel.plot->yAxis->pixelToCoord(pos.y());

        panel.crosshairLine->start->setCoords(xLo, y);
        panel.crosshairLine->end->setCoords  (xHi, y);
        panel.crosshairLine->setVisible(true);

        if (panel.crosshairXLabel)
        {
            int firstCh = -1;
            for (int i = 0; i < m_channels.size() && i < watchParams.size(); i++)
            {
                if (m_channels[i].panelIdx == panelIdx) { firstCh = i; break; }
            }
            const QString unit  = (firstCh >= 0) ? watchParams[firstCh].getUnit() : "";
            const QString label = unit.isEmpty() ? QString::number(y, 'f', 3)
                                                 : QStringLiteral("%1 %2").arg(y, 0, 'f', 3).arg(unit);

            panel.crosshairXLabel->setPositionAlignment(Qt::AlignRight | Qt::AlignVCenter);
            panel.crosshairXLabel->position->setCoords(xHi, y);
            panel.crosshairXLabel->setText(label);
            panel.crosshairXLabel->setVisible(true);
        }

        // No per-channel value labels or circles in horizontal mode
        for (auto *t : panel.crosshairTexts) t->setVisible(false);
        for (auto *c : panel.c1Circles)      c->setVisible(false);
    }

    panel.plot->replot(QCustomPlot::rpQueuedReplot);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mouse-press on one panel — right-click shows the panel context menu.
*
*           While streaming only "Copy image" is available, view changes
*           need the stream stopped.
*
* @param[in]    panelIdx  - Panel index
* @param[in]    event     - Mouse event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::onPanelMousePress(int panelIdx, QMouseEvent *event)
{
    if (event->button() != Qt::RightButton) return;
    if (panelIdx < 0 || panelIdx >= k_maxPanels) return;

    PanelState &panel = m_panels[panelIdx];

    QMenu menu(this);

    QAction *copyImage  = menu.addAction("Copy image");
    QAction *popOut     = menu.addAction(panel.window ? "Return to main window" : "Open in new window");
    popOut->setIcon(popOutIcon(nullptr != panel.window));
    menu.addSeparator();
    QAction *resetZoom  = menu.addAction("Reset zoom");
    menu.addSeparator();
    QAction *autoScale  = menu.addAction("Auto-scale Y");
    autoScale->setCheckable(true);
    autoScale->setChecked(panel.autoYScale);
    QAction *setRange   = menu.addAction("Set Y range...");
    setRange->setEnabled(!panel.autoYScale);

    if (plotRunning)
    {
        for (QAction *action : { autoScale, setRange })
            action->setEnabled(false);
    }

    QAction *chosen = menu.exec(panel.plot->mapToGlobal(event->pos()));

    if (chosen == copyImage)
    {
        QGuiApplication::clipboard()->setPixmap(panel.plot->toPixmap());
    }
    else if (chosen == popOut)
    {
        if (panel.window) panel.window->close();
        else              popOutPanel(panelIdx);
    }
    else if (chosen == resetZoom)
    {
        // Streaming: follow the newest samples again; else the whole
        // imported recording, or the last window
        if (plotRunning)
        {
            m_viewSpan = windowS;
            followLive();
        }
        else if (m_historyImported && !m_history.isEmpty())
        {
            setViewRange(m_history.startTime(), m_history.endTime());
        }
        else
        {
            const double hi = std::max(m_lastT, static_cast<double>(windowS));
            setViewRange(hi - windowS, hi);
        }
    }
    else if (chosen == autoScale)
    {
        panel.autoYScale = !panel.autoYScale;
        if (panel.autoYScale)
        {
            updatePanelYAxis(panelIdx);
            panel.plot->replot();
        }
    }
    else if (chosen == setRange)
    {
        QDialog dlg(this);
        dlg.setWindowTitle(QString("Panel %1 — Y range").arg(panelIdx + 1));
        dlg.setWindowFlags(Qt::Dialog | Qt::WindowCloseButtonHint);

        QFormLayout *form = new QFormLayout(&dlg);

        QDoubleSpinBox *minBox = new QDoubleSpinBox(&dlg);
        QDoubleSpinBox *maxBox = new QDoubleSpinBox(&dlg);
        minBox->setRange(-1e9, 1e9);
        maxBox->setRange(-1e9, 1e9);
        minBox->setDecimals(4);
        maxBox->setDecimals(4);
        minBox->setValue(static_cast<double>(panel.yMin));
        maxBox->setValue(static_cast<double>(panel.yMax));

        form->addRow("Y min:", minBox);
        form->addRow("Y max:", maxBox);

        QDialogButtonBox *btns = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        form->addRow(btns);

        connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

        if (dlg.exec() == QDialog::Accepted
                && minBox->value() < maxBox->value())
        {
            panel.yMin      = static_cast<float>(minBox->value());
            panel.yMax      = static_cast<float>(maxBox->value());
            panel.autoYScale = false;
            panel.plot->yAxis->setRange(panel.yMin, panel.yMax);
            panel.plot->replot();
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show panels with assigned channels, hide the others.
*
*           A panel is shown only while at least one channel is assigned to it.
*           With no assigned channel at all, panel 1 stays as an empty
*           placeholder. Called after every change of channels or assignments.
*
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updatePanelVisibility(bool closeUnusedWindows)
{
    bool used[k_maxPanels] = {};
    bool anyUsed = false;

    for (const ChannelData &ch : std::as_const(m_channels))
    {
        if (ch.panelIdx >= 0 && ch.panelIdx < k_maxPanels)
        {
            used[ch.panelIdx] = true;
            anyUsed = true;
        }
    }

    // Plot window without channels is closed (its plot returns and is hidden),
    // except when the watch list is cleared on port open/close
    if (closeUnusedWindows)
    {
        for (int p = 0; p < k_maxPanels; p++)
        {
            if (m_panels[p].window && !used[p]) m_panels[p].window->close();
        }
    }

    if (!anyUsed) used[0] = true;

    // Panel that stays shown, its X range is current (hidden panels are not redrawn)
    const QCustomPlot *reference = nullptr;
    for (int p = 0; p < k_maxPanels && !reference; p++)
    {
        if (m_panels[p].active && used[p]) reference = m_panels[p].plot;
    }

    for (int p = 0; p < k_maxPanels; p++)
    {
        // A plot in its own window stays shown there, also without channels
        const bool show = used[p] || (nullptr != m_panels[p].window);

        if (!m_panels[p].plot || m_panels[p].active == show) continue;

        m_panels[p].active = show;
        m_panels[p].plot->setVisible(show);

        // Newly shown panel follows the current view
        if (used[p] && reference)
        {
            m_syncingAxes = true;
            m_panels[p].plot->xAxis->setRange(reference->xAxis->range());
            m_syncingAxes = false;
        }
    }

    // Force the VBox layout to assign shown panels their geometry immediately.
    // Without this, the first replot() happens while a widget is still
    // zero-size (QResizeEvent is only queued, not yet delivered).
    m_plotAreaLayout->activate();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set Y-axis label to the shared unit when all signals on the panel
*           share the same unit; clear it when units are mixed or panel is empty.
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updatePanelYLabel(int panelIdx)
{
    if (panelIdx < 0 || panelIdx >= k_maxPanels || !m_panels[panelIdx].plot) return;

    QString sharedUnit;
    bool    hasChannels = false;
    bool    allSame     = true;

    for (int i = 0; i < m_channels.size() && i < watchParams.size(); i++)
    {
        if (m_channels[i].panelIdx != panelIdx) continue;
        const QString unit = watchParams[i].getUnit();
        if (!hasChannels) {
            sharedUnit  = unit;
            hasChannels = true;
        } else if (unit != sharedUnit) {
            allSame = false;
            break;
        }
    }

    m_panels[panelIdx].plot->yAxis->setLabel(
        (hasChannels && allSame && !sharedUnit.isEmpty()) ? sharedUnit : "");
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Reset all plot assignments back to unassigned ("—").
*
*           Removes every graph and crosshair from every panel, hides panels
*           1-4, resets all watch-table plot combos to "—".  Use this to
*           recover from a corrupted legend or to start a fresh layout.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::onResetPlotsClicked()
{
    // Unassign every channel without triggering onChannelPanelChanged
    for (auto &ch : m_channels)
    {
        ch.graph    = nullptr;
        ch.panelIdx = -1;
    }

    // Hard-reset every panel: clear graphs (and their legend entries),
    // clear crosshair items, hide panels 1-4
    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].plot) continue;

        m_panels[p].plot->clearGraphs();   // removes graphs + legend entries

        for (auto *t : m_panels[p].crosshairTexts)
            m_panels[p].plot->removeItem(t);
        m_panels[p].crosshairTexts.clear();

        m_panels[p].plot->yAxis->setLabel("");
    }

    updatePanelVisibility();

    // Reset every plot combo to "—" without firing currentIndexChanged
    for (int row = 0; row < m_watchTable->rowCount(); row++)
    {
        QComboBox *combo = qobject_cast<QComboBox*>(
            m_watchTable->cellWidget(row, eWatchTableCol_Plot));
        if (combo)
        {
            QSignalBlocker blocker(combo);
            combo->setCurrentIndex(0);   // index 0 = "—"
        }
    }

    m_panels[0].plot->replot();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Panel combo box changed for one channel row.
*
*           Removes the old graph, assigns the channel to the new panel, and
*           creates a new graph there.  Activates the panel automatically if it
*           was not yet active.
*
* @param[in]    channelRow  - Row index in watch table / m_channels
* @param[in]    panelIdx    - New panel index (-1 = unassigned)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::onChannelPanelChanged(int channelRow, int panelIdx)
{
    if (channelRow < 0 || channelRow >= m_channels.size()) return;

    ChannelData &ch = m_channels[channelRow];
    const int oldPanelIdx = ch.panelIdx;

    if (oldPanelIdx == panelIdx) return;

    // Remove graph from old panel
    if (oldPanelIdx >= 0 && oldPanelIdx < k_maxPanels
            && m_panels[oldPanelIdx].plot && ch.graph)
    {
        m_panels[oldPanelIdx].plot->removeGraph(ch.graph);
        ch.graph = nullptr;
    }

    ch.panelIdx = panelIdx;

    // Show the target panel, hide the old one if it is now empty
    updatePanelVisibility();

    rebuildChannelGraph(channelRow);

    if (oldPanelIdx >= 0) { rebuildPanelCrosshair(oldPanelIdx); updatePanelYLabel(oldPanelIdx); }
    if (panelIdx    >= 0) { rebuildPanelCrosshair(panelIdx);    updatePanelYLabel(panelIdx);    }

    if (oldPanelIdx >= 0 && m_panels[oldPanelIdx].active)
        m_panels[oldPanelIdx].plot->replot(QCustomPlot::rpQueuedReplot);
    if (panelIdx >= 0 && m_panels[panelIdx].active)
        m_panels[panelIdx].plot->replot(QCustomPlot::rpQueuedReplot);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Derive plot window sample count from window time and rate
*
*           The window is set in seconds, so it keeps its length when the
*           sample rate changes.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateWindowSamples()
{
    windowSamples = std::max(1, static_cast<int>(std::lround(windowS * 1000.0 / watchPeriod)));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show streaming state next to the sidebar title
*
*           While running, a green dot blinks (driven by the redraw timer) and
*           the sample count is shown; stopped shows a grey dot.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateStreamIndicator()
{
    // Called by disableAllWidgets() from the constructor, before the label exists
    if (!m_streamLabel) return;

    // The handle's tooltip tells the streaming state too, for a collapsed sidebar
    if (m_sidebarHandle && m_sidebarHandle->property("streaming").toBool() != plotRunning)
    {
        m_sidebarHandle->setProperty("streaming", plotRunning);
        updateSidebarHandle();
    }

    if (plotRunning)
    {
        const bool bright = ((m_streamTick / PLOTMENU_STREAM_BLINK_TICKS) % 2) == 0;

        m_streamLabel->setText(
            QStringLiteral("<span style='color:%1'>&#9679;</span> Streaming &middot; %2 samples")
                .arg(bright ? GUICOMMON_TEXT_SUCCESS : "#2e6b36")
                .arg(sampleCnt));
    }
    else
    {
        m_streamTick = 0;
        m_streamLabel->setText(
            QStringLiteral("<span style='color:%1'>&#9679;</span> Stopped").arg(GUICOMMON_TEXT_DIM));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Take a plot area out into its own window
*
*           The plot widget is moved, so data, cursors, zoom and the X axis
*           sync with the other plots keep working.
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::popOutPanel(int panelIdx)
{
    PanelState &panel = m_panels[panelIdx];
    if (panel.window) return;

    const QSize  size = panel.plot->size();
    const QPoint pos  = panel.plot->mapToGlobal(QPoint(0, 0));

    m_plotAreaLayout->removeWidget(panel.plot);

    panel.window = new PopOutWindow(panel.plot, QString("Plot %1").arg(panelIdx + 1), 8);
    panel.window->resize(qMax(size.width(), 600), qMax(size.height(), 350));
    panel.window->move(pos + QPoint(40, 40));
    connect(panel.window, &PopOutWindow::closed, this, [this, panelIdx]() { returnPanel(panelIdx); });
    panel.window->show();

    updatePanelVisibility();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Plot window closed: plot area returns to its place in the main window
*
* @param[in]    panelIdx  - Panel index
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::returnPanel(int panelIdx)
{
    PanelState &panel = m_panels[panelIdx];
    if (!panel.window) return;

    PopOutWindow *window = panel.window;
    panel.window = nullptr;

    // Keep the plot order: after the plots before it that are in the main window
    int index = 0;
    for (int p = 0; p < panelIdx; p++)
    {
        if (!m_panels[p].window) index++;
    }
    m_plotAreaLayout->insertWidget(index, panel.plot);

    window->deleteLater();

    // Hidden again when no channel is assigned to it
    updatePanelVisibility();
    panel.plot->replot(QCustomPlot::rpQueuedReplot);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Close every plot window, plot areas return to the main window
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::closePopOuts()
{
    for (int p = 0; p < k_maxPanels; p++)
    {
        if (m_panels[p].window) m_panels[p].window->close();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Collapse the watch channels sidebar to the right, or expand it
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::toggleSidebar()
{
    m_sidebarCollapsed = !m_sidebarCollapsed;
    m_gripDragging     = false;

    if (!m_sidebarCollapsed)
        m_sidebar->setVisible(true);

    // Expand to the dragged width, as far as the page allows. The sidebar
    // keeps its width while the clip slides; the clip has a fixed width
    // during the animation (no resizing).
    const int width  = m_sidebarClip->width();
    const int target = qMin(m_sidebarWidth, sidebarMaxWidth());
    m_sidebarClip->setContentWidth(qMax(width, target));
    m_sidebarGrip->unsetCursor();

    // Start from the current width, so a click during the animation reverses it
    m_sidebarAnim->stop();
    m_sidebarAnim->setStartValue(width);
    m_sidebarAnim->setEndValue(m_sidebarCollapsed ? 0 : target);
    m_sidebarAnim->start();

    updateSidebarHandle();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Expanded sidebar: the layout sizes it again, from its dragged width
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setSidebarResizable()
{
    m_sidebarClip->setMinimumWidth(PLOTMENU_SIDEBAR_WIDTH);
    m_sidebarClip->setMaximumWidth(QWIDGETSIZE_MAX);
    m_sidebarClip->setContentWidth(PLOTMENU_SIDEBAR_WIDTH);
    applySidebarWidth();
    m_sidebarGrip->setCursor(Qt::SplitHCursor);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Size the expanded sidebar to its dragged width
*
*           Only the size hint is set, not a minimum width, so the page can
*           still be made narrower; the sidebar then gives way first, down to
*           PLOTMENU_SIDEBAR_WIDTH, and grows back when the page gets wider.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::applySidebarWidth()
{
    if (m_sidebarCollapsed || m_sidebarAnim->state() == QAbstractAnimation::Running) return;

    m_sidebarClip->setHintWidth(qMin(m_sidebarWidth, sidebarMaxWidth()));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Widest the sidebar can be with the plot card kept at its minimum
*
* @return   Width in px, at least PLOTMENU_SIDEBAR_WIDTH
*/
////////////////////////////////////////////////////////////////////////////////
int PlotMenu::sidebarMaxWidth() const
{
    return qMax(PLOTMENU_SIDEBAR_WIDTH, m_sidebarClip->width() + m_plotCard->width() - PLOTMENU_PLOT_MIN_WIDTH);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Page resized (also in its own window): refit the sidebar width
*
* @param[in]    event - Resize event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);

    // The layout has already placed the children for the new size
    applySidebarWidth();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Sidebar handle arrow and tooltip for the current state
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateSidebarHandle()
{
    m_sidebarHandle->setText(m_sidebarCollapsed ? QStringLiteral("\u2039") : QStringLiteral("\u203A"));

    QString tip = m_sidebarCollapsed ? "Show watch channels" : "Hide watch channels";
    if (plotRunning) tip += " (streaming)";
    m_sidebarHandle->setToolTip(tip);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Copy all shown plot areas to the clipboard as one image
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::copyPlotImage()
{
    QGuiApplication::clipboard()->setPixmap(m_plotArea->grab());

    // Short confirmation on the button itself
    m_copyImageBtn->setText("Copied to clipboard");
    QTimer::singleShot(1500, m_copyImageBtn, [this]() { m_copyImageBtn->setText("Copy plot image"); });
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Give every graph the points of the shown time span and replot
*
*           From the live buffer when it holds the span start, else from the
*           recording (StreamHistory: raw rows of a short span, min/max per
*           pixel of a long one). Called by the redraw timer while streaming
*           and after every drag/zoom, channel or style change.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::refreshView()
{
    // All shown plots have the same X range
    const QCustomPlot *reference = nullptr;
    int                widthPx   = 0;
    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].active || !m_panels[p].plot) continue;
        if (!reference) reference = m_panels[p].plot;
        widthPx = std::max(widthPx, m_panels[p].plot->axisRect()->width());
    }
    if (!reference) return;

    const QCPRange range = reference->xAxis->range();

    double bufferStart = std::numeric_limits<double>::infinity();
    for (const ChannelData &ch : std::as_const(m_channels))
    {
        if (!ch.dataX.isEmpty()) bufferStart = std::min(bufferStart, ch.dataX.first());
    }

    const bool fromHistory = !m_history.isEmpty() && (range.lower < bufferStart);
    QVector<QVector<QPointF>> points;
    if (fromHistory)
        points = m_history.points(range.lower, range.upper, std::max(widthPx, 100));

    for (int i = 0; i < m_channels.size(); i++)
    {
        ChannelData &ch = m_channels[i];
        if (!ch.graph || ch.panelIdx < 0) continue;

        // NaN breaks the line at a gap, but crashes the point rendering
        const bool keepNaN = !ch.showPoints;

        QVector<QCPGraphData> data;

        if (fromHistory)
        {
            if (i < points.size())
            {
                data.reserve(points[i].size());
                for (const QPointF &pt : std::as_const(points[i]))
                {
                    if (keepNaN || !std::isnan(pt.y()))
                        data.append(QCPGraphData(pt.x(), pt.y()));
                }
            }

            // Streamed after a finished recording: from the live buffer
            const double historyEnd = m_history.endTime();
            if (range.upper > historyEnd)
                appendLiveData(data, ch, historyEnd, range.upper, keepNaN, true);
        }
        else
        {
            appendLiveData(data, ch, range.lower, range.upper, keepNaN, false);
        }

        ch.graph->data()->set(data, true);
    }

    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].active || !m_panels[p].plot) continue;
        updatePanelYAxis(p);
        m_panels[p].plot->replot(QCustomPlot::rpQueuedReplot);
    }

    updateTableValues();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Refresh the view soon (once for many drag/zoom steps)
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::scheduleViewRefresh()
{
    // Not yet created while the constructor builds the plots
    if (m_viewTimer && !m_viewTimer->isActive())
        m_viewTimer->start();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Append a channel's live buffer samples of a time span
*
*           One sample more on each side lets the line run on to the plot
*           edges (not before the span when it continues other points).
*
* @param[out]   data        - Graph points, appended to
* @param[in]    ch          - Channel
* @param[in]    lo          - Span start, s
* @param[in]    hi          - Span end, s
* @param[in]    keepNaN     - Keep NaN samples (gaps); false when points are shown
* @param[in]    afterLo     - Only samples after lo (data ends at lo)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::appendLiveData(QVector<QCPGraphData> &data, const ChannelData &ch, double lo, double hi,
                              bool keepNaN, bool afterLo)
{
    const auto begin = ch.dataX.cbegin();
    const auto first = afterLo ? std::upper_bound(begin, ch.dataX.cend(), lo)
                               : std::lower_bound(begin, ch.dataX.cend(), lo);
    const auto last  = std::upper_bound(first, ch.dataX.cend(), hi);

    const qsizetype j0 = afterLo ? (first - begin) : std::max<qsizetype>(0, (first - begin) - 1);
    const qsizetype j1 = std::min<qsizetype>(ch.dataX.size(), (last - begin) + 1);

    data.reserve(data.size() + (j1 - j0));

    for (qsizetype j = j0; j < j1; j++)
    {
        if (keepNaN || !std::isnan(ch.dataY[j]))
            data.append(QCPGraphData(ch.dataX[j], ch.dataY[j]));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show a time span in all plots (set by code, not by the user)
*
* @param[in]    lo  - Span start, s
* @param[in]    hi  - Span end, s
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setViewRange(double lo, double hi)
{
    if (!(hi > lo)) hi = lo + 1.0;

    m_syncingAxes = true;
    for (int p = 0; p < k_maxPanels; p++)
    {
        if (m_panels[p].plot) m_panels[p].plot->xAxis->setRange(lo, hi);
    }
    m_syncingAxes = false;

    updateTimeAxis(QCPRange(lo, hi));
    refreshView();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    The user dragged or zoomed a plot (the others follow already)
*
*           While streaming, the view stops following the newest samples,
*           until it is dragged back to the end or Follow live is pressed.
*
* @param[in]    range   - New X range
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::onViewRangeChanged(const QCPRange &range)
{
    updateTimeAxis(range);

    if (plotRunning)
    {
        // Near the end counts (a vertical drag also sets the X range, while
        // the newest sample moves on)
        m_following = (range.upper >= m_lastT - std::max(0.05 * range.size(), 2.0 * watchPeriod / 1000.0));
        if (m_following) m_viewSpan = range.size();
        if (m_followBtn) m_followBtn->setEnabled(!m_following);
    }

    scheduleViewRefresh();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Time axis format for a span: seconds, from 10 minutes on clock
*           time (mm:ss, hh:mm:ss, days), milliseconds when zoomed in
*
* @param[in]    range   - X range
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateTimeAxis(const QCPRange &range)
{
    // Not yet created while the constructor builds the first plot
    if (!m_clockTicker) return;

    const bool   clock = (range.upper >= 600.0);
    const double span  = range.size();

    if (clock)
    {
        QString format = (range.upper >= 86400.0) ? "%d d %h:%m:%s"
                       : (range.upper >= 3600.0)  ? "%h:%m:%s"
                                                  : "%m:%s";
        if (span < 10.0) format += ".%z";
        m_clockTicker->setTimeFormat(format);
    }

    const int precision = (span < 1.0) ? 3 : (span < 10.0) ? 2 : 1;

    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].plot) continue;
        QCPAxis *axis = m_panels[p].plot->xAxis;

        if (clock && axis->ticker().data() != m_clockTicker.data())
        {
            axis->setTicker(m_clockTicker);
            axis->setLabel("Time");
        }
        else if (!clock)
        {
            if (axis->ticker().data() != m_secondsTicker.data())
            {
                axis->setTicker(m_secondsTicker);
                axis->setLabel("Time (s)");
            }
            axis->setNumberPrecision(precision);
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the newest samples again (while streaming)
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::followLive()
{
    m_following = true;
    if (m_followBtn) m_followBtn->setEnabled(false);

    // From 0 until the first span is full, as a fixed window did
    const double hi = std::max(m_lastT, m_viewSpan);
    setViewRange(hi - m_viewSpan, hi);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Forget the recording shown outside the live buffer
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::dropHistory()
{
    m_history.clear();
    m_historyImported = false;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Cursor time label, in the format of the time axis
*
* @param[in]    s   - Time, s
* @return       "12.34 s", from 10 minutes on "[d d ][hh:]mm:ss.cc"
*/
////////////////////////////////////////////////////////////////////////////////
QString PlotMenu::timeText(double s) const
{
    if (s < 600.0) return QString::number(s, 'f', 2) + " s";

    const qint64 ms  = qRound64(s * 1000.0);
    const qint64 sec = ms / 1000;

    QString text = QString("%1:%2.%3").arg(sec / 60 % 60,    2, 10, QChar('0'))
                                      .arg(sec % 60,         2, 10, QChar('0'))
                                      .arg(ms % 1000 / 10,   2, 10, QChar('0'));
    if (sec >= 3600)  text = QString("%1:").arg(sec / 3600 % 24, 2, 10, QChar('0')) + text;
    if (sec >= 86400) text = QString("%1 d ").arg(sec / 86400) + text;
    return text;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Stream time of the next sample
*
*           The first sample after Clear is at 0. In a segment, samples are
*           one period apart; a new segment starts at the wall-clock time,
*           but never before the gap after the last sample.
*
* @return   Time, s
*/
////////////////////////////////////////////////////////////////////////////////
double PlotMenu::nextSampleTime()
{
    const double period = watchPeriod / 1000.0;

    if (!m_inSegment)
    {
        if (m_lastT < 0.0)
        {
            m_streamClock.start();
            m_segStartT = 0.0;
        }
        else
        {
            if (!m_streamClock.isValid()) m_streamClock.start();
            m_segStartT = std::max(m_streamClock.elapsed() / 1000.0, m_lastT + 2.0 * period);
        }
        m_segSamples = 0;
        m_inSegment  = true;
    }

    m_lastT = m_segStartT + static_cast<double>(m_segSamples) * period;
    m_segSamples++;
    return m_lastT;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    The stream stopped: end the segment with a gap
*
*           An empty sample one period after the last breaks the lines, in
*           the live buffer and in a running recording.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::endStreamSegment()
{
    if (!m_inSegment) return;
    m_inSegment = false;

    m_lastT += watchPeriod / 1000.0;
    for (ChannelData &ch : m_channels)
    {
        ch.dataX.append(m_lastT);
        ch.dataY.append(qQNaN());
    }

    if (m_recorder.isActive())
    {
        const int    columns = watchParams.size();
        const double fileT   = m_lastT - m_recOrigin;
        const qint64 offset  = m_recorder.appendGap(fileT, columns);
        if (offset >= 0)
            m_history.append(offset, m_recorder.pos(), fileT, QVector<double>(columns, qQNaN()));
    }

    updateRecordIndicator();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Start the stream time at 0 again with the next sample
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::resetTimeBase()
{
    m_streamClock.invalidate();
    m_lastT      = -1.0;
    m_segStartT  = 0.0;
    m_segSamples = 0;
    m_inSegment  = false;
}
////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the newest sample of every channel in the watch table
*
*           Called once per redraw, not per sample: at high sample rates
*           the table would otherwise repaint on every streamed line.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateTableValues()
{
    for (int i = 0; i < m_channels.size() && i < watchParams.size(); i++)
    {
        // Newest sample (before a gap), else the last of an imported recording
        const QVector<double> &ys = m_channels[i].dataY;
        double last = qQNaN();
        for (qsizetype j = ys.size() - 1; j >= 0 && j >= ys.size() - 2 && std::isnan(last); j--)
            last = ys[j];
        if (ys.isEmpty() && i < m_history.lastValues().size())
            last = m_history.lastValues()[i];

        setTableValue(i, std::isnan(last) ? "---" : watchParams[i].formatValue(last));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    CSV header of a stream recording
*
*           One column per channel ("Name [unit] (ID x)"). '#' lines hold the
*           start time, the sample period and the plot of each channel for
*           import. The rows (StreamRecorder) have one cell per channel,
*           empty for no value.
*
* @return   Header lines
*/
////////////////////////////////////////////////////////////////////////////////
QByteArray PlotMenu::streamCsvHeader() const
{
    QStringList header = { "Time [s]" };
    QStringList plots;
    for (int i = 0; i < watchParams.size(); i++)
    {
        const Parameter &par = watchParams[i];
        QString col = par.getName();
        if (!par.getUnit().isEmpty()) col += " [" + par.getUnit() + "]";
        col += " (ID " + par.getId() + ")";
        header.append(col.contains(',') ? '"' + col + '"' : col);
        plots.append((i < m_channels.size() && m_channels[i].panelIdx >= 0)
                     ? QString::number(m_channels[i].panelIdx + 1) : "-");
    }

    QString text;
    text += QString("# Shell utility V%1 stream recording\n").arg(APP_VERSION);
    text += "# Started " + QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") + "\n";
    text += QString("# Sample period: %1 ms\n").arg(watchPeriod);
    text += "# Plots: " + plots.join(',') + "\n";
    text += header.join(',') + "\n";
    return text.toUtf8();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Record button: start a recording or stop the running one
*
*           A recording takes every stream sample from now on, over Stop/Run,
*           until Stop recording, a port close or the app closes. The watch
*           channels and the sample rate are fixed meanwhile. What this means
*           is explained before the first recording of a session only.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::toggleRecording()
{
    if (m_recorder.isActive())
    {
        stopRecording();
        return;
    }

    if (watchParams.isEmpty())
    {
        QMessageBox::information(this, "Record", "Add watch channels first.");
        return;
    }

    // What the recording fixes, before the file is chosen
    if (!m_recordInfoShown)
    {
        m_recordInfoShown = true;

        QMessageBox box(QMessageBox::Information, "Record",
                        "Every stream sample is written to a CSV file until you click Stop recording, "
                        "also over Stop/Run. A disconnect ends the recording.", QMessageBox::NoButton, this);
        box.setInformativeText("While recording:\n"
                               "• watch channels cannot be added or removed (also no Read Watch)\n"
                               "• the sample rate cannot be changed\n"
                               "• no Import\n\n"
                               "Plot assignments, colours, the window and the Y axis can still be changed.");
        QPushButton *chooseFile = box.addButton("Choose file...", QMessageBox::AcceptRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(chooseFile);

        // A message box sizes itself from its buttons' minimum widths (see AboutMenu::askToUpdate)
        for (QAbstractButton *btn : box.buttons())
        {
            btn->ensurePolished();
            btn->setMinimumWidth(btn->sizeHint().width());
        }

        box.exec();
        if (box.clickedButton() != chooseFile) return;
    }

    const QString name = GuiCommonExportFileName("plot", "csv");
    const QString path = QFileDialog::getSaveFileName(this, "Record stream", QDir(m_fileDir).filePath(name),
                                                      "CSV files (*.csv);;All files (*)");
    if (path.isEmpty()) return;

    m_fileDir = QFileInfo(path).absolutePath();

    // Viewing an import: the recording starts a new stream
    if (m_historyImported) clearChart();

    if (!m_recorder.start(path, streamCsvHeader()))
    {
        QMessageBox::warning(this, "Record", "Cannot write file:\n" + m_recorder.errorString());
        return;
    }

    // File time 0 is now; from here on the recording is the view's history
    m_recOrigin = std::max(m_lastT, 0.0);
    m_history.beginLive(path, watchParams.size(), m_recOrigin, [this]() { m_recorder.flush(); });

    m_recordTimer->start();
    updateControls();
    updateRecordIndicator();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Close the recording file
*
* @param[in]    error   - Why it stopped if the file could not be written,
*                         empty when the user stopped it
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::stopRecording(const QString &error)
{
    const QString path = QDir::toNativeSeparators(m_recorder.path());

    m_recorder.stop();
    m_recordTimer->stop();
    updateControls();
    updateRecordIndicator();

    if (!error.isEmpty())
        QMessageBox::warning(this, "Record", "Recording stopped, the file cannot be written:\n" + error + "\n\n" + path);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the recording time and file below the Record button
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateRecordIndicator()
{
    if (!m_recordLabel) return;

    const bool recording = m_recorder.isActive();
    m_recordLabel->setVisible(recording);
    if (!recording) return;

    const qint64 s = m_recorder.elapsedMs() / 1000;
    QString time = QString("%1:%2:%3").arg(s / 3600 % 24, 2, 10, QChar('0'))
                                      .arg(s / 60 % 60,   2, 10, QChar('0'))
                                      .arg(s % 60,        2, 10, QChar('0'));
    if (s >= 86400) time = QString("%1 d ").arg(s / 86400) + time;

    m_recordLabel->setText(QString("<span style='color:%1'>&#9679;</span> %2 %3 &middot; %4")
                               .arg(GUICOMMON_TEXT_ERROR)
                               .arg(plotRunning ? "Recording" : "Recording, paused")
                               .arg(time)
                               .arg(QFileInfo(m_recorder.path()).fileName().toHtmlEscaped()));
    m_recordLabel->setToolTip(QDir::toNativeSeparators(m_recorder.path()));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Enable the buttons by port, parameters, channels and recording
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::updateControls()
{
    const bool recording = m_recorder.isActive();

    // Live plotting needs the port and the parameters of the device. A stream
    // that already runs can always be stopped.
    const bool live = m_portOpen && m_parametersLoaded;

    ui->settingsBtn->setEnabled(live);
    ui->watchSaveBtn->setEnabled(live);
    ui->readWatchBtn->setEnabled(live && !recording);
    ui->startStopBtn->setEnabled((live || (m_portOpen && plotRunning)) && getWatchChannelCount() > 0);

    // Called by enable/disableAllWidgets() from the constructor, before the buttons exist
    if (!m_recordBtn) return;

    // A recording needs the port: a port close ends it
    m_recordBtn->setEnabled(live || recording);
    m_recordBtn->setText(recording ? "Stop recording" : "Record");
    m_recordBtn->setIcon(recordIcon(recording));
    m_importBtn->setEnabled(!recording);

    // Say what is missing
    const QString hint = m_parametersLoaded ? QString() : QStringLiteral("Read the parameters first");
    for (QPushButton *btn : { ui->settingsBtn, ui->watchSaveBtn, ui->readWatchBtn, ui->startStopBtn })
        btn->setToolTip(hint);
    m_recordBtn->setToolTip(m_parametersLoaded ? QString(PLOTMENU_RECORD_TOOLTIP) : hint);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameters of the device read or gone: live plotting needs them,
*           viewing a recording does not
*
* @param[in]    loaded  - At least one parameter is loaded
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setParametersLoaded(const bool loaded)
{
    m_parametersLoaded = loaded;
    updateControls();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Tell the user that the watch channels are fixed while recording
*
* @return   True if a recording runs (the change must not happen)
*/
////////////////////////////////////////////////////////////////////////////////
bool PlotMenu::channelsLocked()
{
    if (!m_recorder.isActive()) return false;

    QMessageBox::information(this, "Watch channels",
                             "The watch channels cannot change while recording. Stop the recording first.");
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Import a recording (CSV file) for viewing
*
*           Replaces the watch channels and data. The whole recording is
*           shown; only an index stays in memory and the shown span is read
*           from the file (StreamHistory). Works without a device; channel
*           IDs from the file are kept, so on the same device the channels can
*           be streamed again with Run (which ends viewing the file).
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::importStream()
{
    if (channelsLocked()) return;

    if (plotRunning)
    {
        QMessageBox::information(this, "Import stream", "Stop the stream first.");
        return;
    }

    if (!watchParams.isEmpty()
        && QMessageBox::Yes != QMessageBox::question(this, "Import stream",
                                                     "Replace the current watch channels and plot data?"))
    {
        return;
    }

    const QString path = QFileDialog::getOpenFileName(this, "Import stream", m_fileDir,
                                                      "CSV files (*.csv);;All files (*)");
    if (path.isEmpty()) return;

    m_fileDir = QFileInfo(path).absolutePath();

    QProgressDialog progress("Reading " + QFileInfo(path).fileName() + "...", "Cancel", 0, 1000, this);
    progress.setWindowTitle("Import stream");
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);

    StreamHistory history;
    const bool ok = history.load(path, [&progress](qint64 done, qint64 total)
    {
        progress.setValue(total > 0 ? static_cast<int>(done * 1000 / total) : 0);
        return !progress.wasCanceled();
    });
    progress.reset();

    if (!ok)
    {
        if (!history.errorString().isEmpty())
            QMessageBox::warning(this, "Import stream", "Cannot read file:\n" + history.errorString());
        return;
    }

    const StreamCsvHeader header = history.header();
    if (header.columns.size() > WATCH_PARAM_MAX)
    {
        QMessageBox::warning(this, "Import stream",
                             QString("File has %1 channels, at most %2 are supported.").arg(header.columns.size()).arg(WATCH_PARAM_MAX));
        return;
    }

    // "Name [unit] (ID x)", unit and ID optional
    static const QRegularExpression colRe("^(.*?)(?:\\s*\\[(.*)\\])?(?:\\s*\\(ID\\s+([^)]+)\\))?$");

    clearWatch();

    for (int i = 0; i < header.columns.size(); i++)
    {
        const QRegularExpressionMatch m = colRe.match(header.columns[i]);

        // Imported channels are shown as float, the file has no type
        watchParams.append(Parameter(QString(), m.captured(3).trimmed(), m.captured(1).trimmed(), QString(),
                                     m.captured(2).trimmed(), "0", "0", "0", false, false, ePARAMETER_TYPE_FLOAT, QString()));

        ChannelData ch;
        ch.color = kPalette[i % 16];
        bool plotOk = false;
        const int plot = header.plots.value(i).trimmed().toInt(&plotOk);
        ch.panelIdx = (plotOk && plot >= 1 && plot <= k_maxPanels) ? plot - 1 : (header.plots.isEmpty() ? 0 : -1);
        m_channels.append(ch);
    }

    m_history         = std::move(history);
    m_historyImported = true;

    // Period from the file, else the mean sample distance
    if (header.periodMs > 0)
        watchPeriod = header.periodMs;
    else if (m_history.rows() > 1)
        watchPeriod = std::max(10, static_cast<int>(std::lround((m_history.endTime() - m_history.startTime()) * 1000.0
                                                                / (m_history.rows() - 1))));
    updateWindowSamples();

    sampleCnt   = static_cast<int>(std::min<qint64>(m_history.rows(), std::numeric_limits<int>::max()));
    m_lastT     = m_history.endTime();
    m_following = false;

    updatePanelVisibility();
    for (int i = 0; i < m_channels.size(); i++)
        rebuildChannelGraph(i);

    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].plot) continue;
        rebuildPanelCrosshair(p);
        updatePanelYLabel(p);
    }

    showTable();
    setPlotLiveMode(false);
    updateStreamIndicator();

    // Whole recording in view
    setViewRange(m_history.startTime(), m_history.endTime());

    updateControls();
}
////////////////////////////////////////////////////////////////////////////////
// 30fps redraw timer
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Timer tick while streaming: move the view with the newest sample
*           (when following) and give the graphs their points
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::onRedrawTimer()
{
    // No sample since the last frame: nothing to redraw (at low sample
    // rates most ticks), only the streaming indicator keeps blinking
    if (sampleCnt == m_drawnSampleCnt)
    {
        m_streamTick++;
        if ((m_streamTick % PLOTMENU_STREAM_BLINK_TICKS) == 0)
            updateStreamIndicator();
        return;
    }
    m_drawnSampleCnt = sampleCnt;

    if (m_following)
    {
        const double hi = std::max(m_lastT, m_viewSpan);
        setViewRange(hi - m_viewSpan, hi);   // refreshes the view
    }
    else
    {
        refreshView();
    }

    m_streamTick++;
    if ((m_streamTick % PLOTMENU_STREAM_BLINK_TICKS) == 0)
        updateStreamIndicator();
}
////////////////////////////////////////////////////////////////////////////////
// Button slots
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Clear button clicked — discard all channel data and reset axes
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::on_clearBtn_clicked()
{
    clearChart();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Run / Stop button
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::on_startStopBtn_clicked()
{
    if (plotRunning)
    {
        plotRunning = false;
        ui->startStopBtn->setText("Run");
        updateStreamIndicator();
        endStreamSegment();

        m_redrawTimer->stop();
        setPlotLiveMode(false);

        // Final repaint
        refreshView();

        sendWatchStop();
    }
    else
    {
        if (getWatchChannelCount() > 0)
        {
            // An imported recording is only viewed: the stream starts anew
            if (m_historyImported) clearChart();

            plotRunning = true;
            ui->startStopBtn->setText("Stop");
            updateStreamIndicator();
            updateRecordIndicator();

            // Hide any crosshairs left over from paused state
            for (int p = 0; p < k_maxPanels; p++)
                if (m_panels[p].active) hidePanelCrosshair(p);

            // View follows the newest samples, one measurement window wide
            m_viewSpan = windowS;
            followLive();

            setPlotLiveMode(true);
            sendWatchChannels();
            sendWatchSampleRate(watchPeriod);
            sendWatchStart();
            m_redrawTimer->start();
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Settings button clicked — open the plot settings dialog
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::on_settingsBtn_clicked()
{
    PlotSettings::Settings s = {};
    s.windowS     = windowS;
    s.watchPeriod = watchPeriod;
    // Y scale is per-panel (right-click menu); pass panel 1 values for display
    s.autoYScale  = m_panels[0].autoYScale;
    s.yMax        = m_panels[0].yMax;
    s.yMin        = m_panels[0].yMin;

    PlotSettings dlg(this);
    dlg.setSettings(s);
    dlg.setRateLocked(m_recorder.isActive());

    if (dlg.exec() == QDialog::Accepted)
    {
        const PlotSettings::Settings applied = dlg.getSettings();

        windowS = applied.windowS;

        if (watchPeriod != applied.watchPeriod)
        {
            // Samples from now on are apart by the new period
            if (m_inSegment)
            {
                m_segStartT  = m_lastT + applied.watchPeriod / 1000.0;
                m_segSamples = 0;
            }
            sendWatchSampleRate(applied.watchPeriod);
        }

        updateWindowSamples();

        // Y axis for all plots (right-click on a plot still changes it alone)
        for (int p = 0; p < k_maxPanels; p++)
        {
            m_panels[p].autoYScale = applied.autoYScale;
            m_panels[p].yMin       = applied.yMin;
            m_panels[p].yMax       = applied.yMax;

            if (!m_panels[p].plot) continue;

            if (applied.autoYScale)
                updatePanelYAxis(p);
            else
                m_panels[p].plot->yAxis->setRange(applied.yMin, applied.yMax);
        }

        AppSettings::setValue(AppSettingsKey::PlotWindowS,    windowS);
        AppSettings::setValue(AppSettingsKey::PlotAutoYScale, applied.autoYScale);
        AppSettings::setValue(AppSettingsKey::PlotYMin,       applied.yMin);
        AppSettings::setValue(AppSettingsKey::PlotYMax,       applied.yMax);

        // Window: the span shown while following
        m_viewSpan = windowS;
        if (plotRunning && m_following) followLive();
        else                            refreshView();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Save Watch button clicked — send watch_save command to device
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::on_watchSaveBtn_clicked()
{
    cmdType = Cli::CommandType::WatchSave;
    sendWatchCommand("watch_save");
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Read Watch button clicked — send watch_info command to rebuild channel list
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::on_readWatchBtn_clicked()
{
    if (channelsLocked()) return;

    dropHistory();
    watchParams.clear();
    m_channels.clear();
    clearTable();
    updatePanelVisibility();

    cmdType = Cli::CommandType::WatchInfo;
    sendWatchCommand("watch_info");
}

////////////////////////////////////////////////////////////////////////////////
// Widget enable / disable
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Enable all widgets — slot triggered on COM port open
*
*           Watch channels, their style and the plotted data stay from
*           before (also when another device is connected): the user starts
*           plotting again with Run.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::enableAllWidgets()
{
    ui->clearBtn->setEnabled(true);

    m_portOpen = true;
    updateControls();

    m_pendingResponses = 0;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Clear watch channels, their table rows and all panel graphs
*
*           Called before a stream import replaces the channels.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::clearWatch()
{
    // Called by disableAllWidgets() from the constructor, before the table exists
    if (!m_watchTable) return;

    watchParams.clear();
    m_channels.clear();
    clearTable();

    // The recording's columns are gone with the channels
    dropHistory();
    resetTimeBase();

    // Clear all panel graphs
    for (int p = 0; p < k_maxPanels; p++)
    {
        if (!m_panels[p].plot) continue;
        m_panels[p].plot->clearGraphs();

        for (auto *t : m_panels[p].crosshairTexts)
            m_panels[p].plot->removeItem(t);
        m_panels[p].crosshairTexts.clear();

        m_panels[p].plot->yAxis->setLabel("");

        if (m_panels[p].active)
            m_panels[p].plot->replot();
    }

    updatePanelVisibility(false);   // plot windows stay open on disconnect

    sampleCnt = 0;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Disable all widgets — slot triggered on COM port close
*
*           Stops plotting and ends a recording. Watch channels and the plotted
*           data stay (device reset, tests without the device) and can be
*           zoomed and exported.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::disableAllWidgets()
{
    ui->clearBtn->setEnabled(false);

    plotRunning = false;
    ui->startStopBtn->setText("Run");
    updateStreamIndicator();

    m_portOpen = false;

    // The recording ends with the port (the file stays viewable), before the
    // segment end, so the file ends with the last sample, not a gap row
    if (m_recorder.isActive()) stopRecording();

    endStreamSegment();
    updateControls();
    updateRecordIndicator();

    // Also called from the constructor, before the plots exist
    if (m_redrawTimer)
    {
        m_redrawTimer->stop();
        setPlotLiveMode(false);
        refreshView();
    }

    m_pendingResponses = 0;
}

////////////////////////////////////////////////////////////////////////////////
// Incoming line handlers
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Normal (non-stream) line received from device — handle command responses
*
*           Processes watch_save and watch_info acknowledgements and updates
*           button colours and plot state accordingly.
*
* @param[in]    line    - Received text line (without terminator)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::newLineReceived(const QString &line)
{
    if (line.isEmpty()) return;

    if (m_pendingResponses > 0) m_pendingResponses--;

    switch (cmdType)
    {
        case Cli::CommandType::WatchSave:
            changePushButtonBgColor(ui->watchSaveBtn,
                line.contains("OK") ? GUICOMMON_BRAND_GREEN : GUICOMMON_BRAND_RED);
            watchSaveBtn_timer->start(2000);
            break;

        case Cli::CommandType::WatchInfo:
        {
            if (line.contains("OK"))
            {
                QStringList args = line.trimmed().remove(0, 2).split(',', Qt::SkipEmptyParts);
                for (QString &a : args) a = a.trimmed();

                if (args.size() >= 3)
                {
                    const int  rate   = args[0].toInt();
                    const bool active = args[1].toInt();
                    const int  numOf  = args[2].toInt();

                    if ((args.size() - 3) == numOf)
                    {
                        for (int ch = 0; ch < numOf; ch++)
                            emit watchInfoRead(args[ch + 3]);

                        if (active != plotRunning)
                        {
                            plotRunning = active;
                            ui->startStopBtn->setText(plotRunning ? "Stop" : "Run");
                            updateStreamIndicator();
                            if (plotRunning)
                            {
                                setPlotLiveMode(true);
                                followLive();
                                m_redrawTimer->start();
                            }
                            else
                            {
                                m_redrawTimer->stop();
                                setPlotLiveMode(false);
                                endStreamSegment();
                            }
                            updateRecordIndicator();
                        }

                        watchPeriod = rate;
                        updateWindowSamples();
                        updateControls();

                        changePushButtonBgColor(ui->readWatchBtn, GUICOMMON_BRAND_GREEN);
                        watchInfoBtn_timer->start(2000);
                        cmdType = Cli::CommandType::Unknown;
                        return;
                    }
                }
            }
            changePushButtonBgColor(ui->readWatchBtn, GUICOMMON_BRAND_RED);
            watchInfoBtn_timer->start(2000);
            break;
        }

        case Cli::CommandType::WatchStart:
        case Cli::CommandType::WatchStop:
            break;

        default:
            break;
    }

    cmdType = Cli::CommandType::Unknown;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Stream line received — buffer data (and record it); rendering
*           happens in onRedrawTimer. NaN tokens store qQNaN() (no value).
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::newLineReceivedStream(const QString &line)
{
    if (line.isEmpty() || !plotRunning)
        return;

    const QStringList channels = line.trimmed().split(',', Qt::SkipEmptyParts);

    if (getWatchChannelCount() != channels.count())
        return;

    const double timeS = nextSampleTime();

    // Live buffer: at least the window, trimmed in steps (not per sample)
    const int keep = std::max(windowSamples, PLOTMENU_LIVE_MIN_SAMPLES) + PLOTMENU_DATA_MARGIN;

    QVector<double> values(channels.size());
    for (int i = 0; i < channels.size(); i++)
    {
        const QString &ch    = channels[i];
        const bool     isNan = (ch.compare(QLatin1String("nan"), Qt::CaseInsensitive) == 0);
        const float    val   = isNan ? 0.0f : ch.toFloat();

        values[i] = (isNan || std::isnan(val)) ? qQNaN() : static_cast<double>(val);
        m_channels[i].dataX.append(timeS);
        m_channels[i].dataY.append(values[i]);

        if (m_channels[i].dataX.size() > keep + keep / 8)
        {
            m_channels[i].dataX.remove(0, m_channels[i].dataX.size() - keep);
            m_channels[i].dataY.remove(0, m_channels[i].dataY.size() - keep);
        }
    }

    if (m_recorder.isActive())
    {
        const double fileT  = timeS - m_recOrigin;
        const qint64 offset = m_recorder.appendRow(fileT, channels);
        if (offset < 0) stopRecording(m_recorder.errorString());
        else            m_history.append(offset, m_recorder.pos(), fileT, values);
    }

    sampleCnt++;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Add a parameter to the watch list — public slot.
*
*           New channels default to panel 1 so they are immediately visible.
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::addToWatch(Parameter *par)
{
    if (!par)
        return;

    // Channels are fixed while recording; strings and byte arrays are no samples
    if (channelsLocked() || !par->isNumeric())
    {
        emit watchAddResult(par->getId(), eGUICOMMON_ADD_FAILED);
        return;
    }

    for (const Parameter &watched : std::as_const(watchParams))
    {
        if (watched.getId() == par->getId())
        {
            emit watchAddResult(par->getId(), eGUICOMMON_ADD_EXISTS);
            return;
        }
    }

    dropHistory();

    if (getWatchChannelCount() < WATCH_PARAM_MAX)
    {
        // Copy: PAR clears and rebuilds its parameters on every read
        watchParams.append(*par);

        ChannelData ch;
        ch.panelIdx = -1;   // user assigns to a panel explicitly via the combo
        ch.graph    = nullptr;
        ch.color    = kPalette[m_channels.size() % 16];
        m_channels.append(ch);

        const int newIdx = m_channels.size() - 1;
        rebuildChannelGraph(newIdx);
        rebuildPanelCrosshair(ch.panelIdx >= 0 ? ch.panelIdx : 0);

        appendWatchToTable(*par);

        if (plotRunning)
            sendWatchChannels();

        emit parameterAddedToWatch(par);
        emit watchAddResult(par->getId(), eGUICOMMON_ADD_OK);
        updateControls();
    }
    else
    {
        emit parameterAddedToWatch(nullptr);
        emit watchAddResult(par->getId(), eGUICOMMON_ADD_FAILED);
    }
}

////////////////////////////////////////////////////////////////////////////////
// Watch table setup
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Configure columns, headers and resize modes of m_watchTable.
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setupWatchTable()
{
    m_watchTable->setColumnCount(eWatchTableColNumOf);
    m_watchTable->setHorizontalHeaderLabels(
        {"", " Channel", " Value", " Unit", " Plot", ""});
    m_watchTable->setObjectName("watchChannelTable");   // smaller header font in style.css
    m_watchTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_watchTable->horizontalHeader()->setFont(k_watchTableFont);
    m_watchTable->verticalHeader()->setVisible(false);
    // Fixed sizes only: a content-sized row or column is re-measured on
    // every value update, i.e. per streamed sample
    m_watchTable->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_watchTable->verticalHeader()->setDefaultSectionSize(28);
    m_watchTable->setShowGrid(false);

    // Long channel names are cut with "..." (full name in tooltip) instead of
    // pushing value, plot and remove columns out of the sidebar
    m_watchTable->setWordWrap(false);
    m_watchTable->setTextElideMode(Qt::ElideRight);
    m_watchTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_watchTable->horizontalHeader()->setSectionResizeMode(eWatchTableCol_Color,   QHeaderView::Fixed);
    m_watchTable->setColumnWidth(eWatchTableCol_Color, 24);

    m_watchTable->horizontalHeader()->setSectionResizeMode(eWatchTableCol_Ch,      QHeaderView::Stretch);

    // Fixed, so columns do not jump while values change width
    m_watchTable->horizontalHeader()->setSectionResizeMode(eWatchTableCol_Value,   QHeaderView::Fixed);
    m_watchTable->setColumnWidth(eWatchTableCol_Value, 70);
    m_watchTable->horizontalHeaderItem(eWatchTableCol_Value)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_watchTable->horizontalHeader()->setSectionResizeMode(eWatchTableCol_Unit,    QHeaderView::Fixed);
    m_watchTable->setColumnWidth(eWatchTableCol_Unit, 48);

    m_watchTable->horizontalHeader()->setSectionResizeMode(eWatchTableCol_Plot,    QHeaderView::Fixed);
    m_watchTable->setColumnWidth(eWatchTableCol_Plot, 50);
    m_watchTable->horizontalHeaderItem(eWatchTableCol_Plot)->setTextAlignment(Qt::AlignHCenter | Qt::AlignVCenter);

    m_watchTable->horizontalHeader()->setSectionResizeMode(eWatchTableCol_Remove,  QHeaderView::Fixed);
    m_watchTable->setColumnWidth(eWatchTableCol_Remove, 30);
}

////////////////////////////////////////////////////////////////////////////////
// Watch table helpers
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Clear the watch channel table
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::clearTable()
{
    m_watchTable->setRowCount(0);
    m_watchTable->clearContents();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Append a watch channel row to the watch table
*
*           Creates a colour-picker button, a panel-assignment combo box, and a
*           remove button for the new row.
*
* @param[in]    par     - Parameter to add as a watch channel row
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::appendWatchToTable(const Parameter &par)
{
    const int row = m_watchTable->rowCount();
    m_watchTable->insertRow(row);

    const QVector<QString> cols = { "", par.getName(), par.getValueStr(), par.getUnit(),
                                    "", "" };
    for (int col = 0; col < eWatchTableColNumOf; col++)
    {
        QTableWidgetItem *item = new QTableWidgetItem(cols[col]);
        item->setFlags(Qt::ItemIsEnabled);
        item->setFont(k_watchTableFont);
        item->setTextAlignment((col == eWatchTableCol_Value)
                               ? (Qt::AlignRight | Qt::AlignVCenter)
                               : (Qt::AlignLeft  | Qt::AlignVCenter));
        if (col == eWatchTableCol_Ch)
            item->setToolTip(par.getName());
        m_watchTable->setItem(row, col, item);
    }

    // Colour button — small square filled with the signal colour, opens the signal style
    const QColor initColor   = (row < m_channels.size()) ? m_channels[row].color
                                                          : kPalette[row % 16];
    const int    initOpacity = (row < m_channels.size()) ? m_channels[row].opacity : 100;
    QPushButton *colorBtn = new QPushButton(m_watchTable);
    colorBtn->setFixedSize(14, 14);
    colorBtn->setToolTip("Click to change signal colour, opacity and line style");
    colorBtn->setStyleSheet(swatchStyle(initColor, initOpacity));
    colorBtn->setProperty("row", row);
    connect(colorBtn, &QPushButton::clicked,
            [this, colorBtn]()
            {
                openChannelStyle(colorBtn->property("row").toInt(), colorBtn);
            });
    QWidget *colorWrap = new QWidget(m_watchTable);
    QHBoxLayout *colorLay = new QHBoxLayout(colorWrap);
    colorLay->addWidget(colorBtn);
    colorLay->setAlignment(Qt::AlignCenter);
    colorLay->setContentsMargins(0, 0, 0, 0);
    m_watchTable->setCellWidget(row, eWatchTableCol_Color, colorWrap);

    // Panel assignment combo (—, 1 … k_maxPanels)
    QComboBox *plotCombo = new QComboBox(m_watchTable);
    plotCombo->setFont(k_watchTableFont);
    plotCombo->addItem("—");
    for (int p = 0; p < k_maxPanels; p++)
        plotCombo->addItem(QString::number(p + 1));

    // Reflect current assignment: panelIdx -1 → index 0; 0 → 1; etc.
    const int currentPanelIdx = (row < m_channels.size()) ? m_channels[row].panelIdx : -1;
    plotCombo->setCurrentIndex(currentPanelIdx + 1);
    plotCombo->setProperty("row", row);

    connect(plotCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            [this, plotCombo](int comboIdx)
            {
                const int r    = plotCombo->property("row").toInt();
                const int pIdx = comboIdx - 1;   // 0="—"→-1, 1→0, …
                onChannelPanelChanged(r, pIdx);
            });

    m_watchTable->setCellWidget(row, eWatchTableCol_Plot, plotCombo);

    // Remove button — small flat cross, red on hover
    QPushButton *btn = new QPushButton(QString::fromUtf8("✕"), m_watchTable);
    btn->setProperty("tableAction", true);
    btn->setFixedSize(22, 22);
    btn->setToolTip("Remove from watch");
    btn->setProperty("row", row);
    connect(btn, &QPushButton::clicked, this, &PlotMenu::tableRemoveButtonPressed);
    QWidget *btnWrap = new QWidget(m_watchTable);
    QHBoxLayout *btnLay = new QHBoxLayout(btnWrap);
    btnLay->addWidget(btn);
    btnLay->setAlignment(Qt::AlignCenter);
    btnLay->setContentsMargins(0, 0, 0, 0);
    m_watchTable->setCellWidget(row, eWatchTableCol_Remove, btnWrap);

    repaintTable();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Repaint all watch table rows with alternating background colours
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::repaintTable()
{
    for (int row = 0; row < m_watchTable->rowCount(); row++)
    {
        setTableRowBg  (row, (row & 1) ? GUICOMMON_TABLE_BG_ODD : GUICOMMON_TABLE_BG_EVEN);
        setTableRowFg  (row, GUICOMMON_TABLE_FG_NORMAL);
        setTableRowFont(row, k_watchTableFont);
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Rebuild the complete watch table from the current watchParams list
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::showTable()
{
    clearTable();
    for (const Parameter &par : std::as_const(watchParams))
        appendWatchToTable(par);
    repaintTable();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set background colour for a single watch table cell
*
* @param[in]    row     - Row index
* @param[in]    col     - Column index
* @param[in]    color   - Background colour
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setTableItemBg(const int row, const int col, const QColor color)
{
    QTableWidgetItem *it = getTableItem(m_watchTable, row, col);
    if (it) it->setBackground(QBrush(color));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set background colour for all cells in a watch table row
*
* @param[in]    row     - Row index
* @param[in]    color   - Background colour
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setTableRowBg(const int row, const QColor color)
{
    for (int col = 0; col < eWatchTableColNumOf; col++)
        setTableItemBg(row, col, color);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set foreground colour for a single watch table cell
*
* @param[in]    row     - Row index
* @param[in]    col     - Column index
* @param[in]    color   - Foreground colour
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setTableItemFg(const int row, const int col, const QColor color)
{
    QTableWidgetItem *it = getTableItem(m_watchTable, row, col);
    if (it) it->setForeground(QBrush(color));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set foreground colour for all cells in a watch table row
*
* @param[in]    row     - Row index
* @param[in]    color   - Foreground colour
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setTableRowFg(const int row, const QColor color)
{
    for (int col = 0; col < eWatchTableColNumOf; col++)
        setTableItemFg(row, col, color);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set font for a single watch table cell
*
* @param[in]    row     - Row index
* @param[in]    col     - Column index
* @param[in]    font    - Font to apply
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setTableItemFont(const int row, const int col, const QFont font)
{
    QTableWidgetItem *it = getTableItem(m_watchTable, row, col);
    if (it) it->setFont(font);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set font for all cells in a watch table row
*
* @param[in]    row     - Row index
* @param[in]    font    - Font to apply
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setTableRowFont(const int row, const QFont font)
{
    for (int col = 0; col < eWatchTableColNumOf; col++)
        setTableItemFont(row, col, font);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Update the displayed value in the Value column of a watch table row
*
* @param[in]    row     - Row index
* @param[in]    value   - Value string to display
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::setTableValue(const int row, const QString value)
{
    QTableWidgetItem *it = getTableItem(m_watchTable, row, eWatchTableCol_Value);
    if (it) it->setText(value);
}

////////////////////////////////////////////////////////////////////////////////
// Table action handlers
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Remove-channel button pressed — removes channel from watch list and table
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::tableRemoveButtonPressed()
{
    const QPushButton *btn = qobject_cast<const QPushButton*>(sender());
    if (!btn) return;

    const int row = btn->property("row").toInt();
    if (row < 0 || row >= watchParams.size() || channelsLocked()) return;

    dropHistory();

    const int panelIdx = (row < m_channels.size()) ? m_channels[row].panelIdx : -1;

    // Remove graph from its panel
    if (row < m_channels.size() && m_channels[row].graph && panelIdx >= 0)
    {
        m_panels[panelIdx].plot->removeGraph(m_channels[row].graph);
        m_channels[row].graph = nullptr;
    }

    watchParams.removeAt(row);
    if (row < m_channels.size()) m_channels.removeAt(row);

    showTable();
    sendWatchChannels();

    if (panelIdx >= 0)
    {
        rebuildPanelCrosshair(panelIdx);
        updatePanelYLabel(panelIdx);
        updatePanelVisibility();   // hide panel if now empty
        if (m_panels[panelIdx].active)
            m_panels[panelIdx].plot->replot(QCustomPlot::rpQueuedReplot);
    }

    updateControls();
}



////////////////////////////////////////////////////////////////////////////////
// Device communication (unchanged)
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Send watch_channel command with all currently watched parameter IDs
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::sendWatchChannels()
{
    QString cmd;
    if (watchParams.isEmpty())
    {
        cmd = "watch_channel ";
    }
    else
    {
        QVector<QString> ids;
        for (const Parameter &par : std::as_const(watchParams))
            ids.append(par.getId());
        cmd = QStringLiteral("watch_channel %1").arg(ids.join(','));
        cmdType = Cli::CommandType::WatchChannel;
    }
    sendWatchCommand(cmd);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Send watch_rate command to set the device streaming interval
*
* @param[in]    rate    - Desired sample period in milliseconds (10 … 60000)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::sendWatchSampleRate(const int rate)
{
    // Device range, 10 ms steps (CLI_CFG_PAR_HNDL_PERIOD_MS)
    if (rate >= 10 && rate <= 60000)
    {
        watchPeriod = rate;
        updateWindowSamples();
        const QString cmd = "watch_rate " + QString::number(rate);
        cmdType = Cli::CommandType::WatchRate;
        sendWatchCommand(cmd);
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Send watch_start command to begin device streaming
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::sendWatchStart()
{
    cmdType = Cli::CommandType::WatchStart;
    sendWatchCommand("watch_start");
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Send watch_stop command to halt device streaming
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::sendWatchStop()
{
    cmdType = Cli::CommandType::WatchStop;
    sendWatchCommand("watch_stop");
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Send a watch command, echo it and count its pending response
*
* @param[in]    cmd     - Command
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::sendWatchCommand(const QString &cmd)
{
    m_pendingResponses++;
    emit transmitCommand(cmd);
    emit printCommand   (cmd);
}

////////////////////////////////////////////////////////////////////////////////
// Timer callbacks
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Watch-save button flash timer callback — restore original button style
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::watchSaveBtnTimerExpire()  { resetPushButtonBgColor(ui->watchSaveBtn); }

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Watch-info button flash timer callback — restore original button style
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::watchInfoBtnTimerExpire()  { resetPushButtonBgColor(ui->readWatchBtn); }

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Start/Stop button flash timer callback — restore original button style
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotMenu::startStopBtnTimerExpire()  { resetPushButtonBgColor(ui->startStopBtn); }

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
