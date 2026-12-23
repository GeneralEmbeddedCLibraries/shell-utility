// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      PlotMenu.h
*@brief     Real-time plotting of watched channels
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef PLOTMENU_H
#define PLOTMENU_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QLabel>
#include <QTimer>
#include <QMouseEvent>
#include <QPushButton>
#include <QTableWidget>
#include <QComboBox>
#include <QVBoxLayout>
#include <QToolButton>
#include <QVariantAnimation>
#include <QElapsedTimer>
#include <cmath>

#include "qcustomplot.h"
#include "PopOutWindow.h"
#include "core/Parameter.h"
#include "core/StreamHistory.h"
#include "core/StreamRecorder.h"
#include "comm/Cli.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

namespace Ui {
class PlotMenu;
}

////////////////////////////////////////////////////////////////////////////////
// PlotMenu class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Holds the PLOT sidebar right-aligned and at least contentWidth wide, so
 *  animating this widget's width slides the sidebar out to the right instead
 *  of squeezing it. Its size hint is the width the sidebar was dragged to.
 */
class PlotMenu_SidebarClip : public QWidget
{
public:
    PlotMenu_SidebarClip(QWidget *content, QWidget *parent) : QWidget(parent), m_content(content)
    {
        content->setParent(this);
    }

    void setContentWidth(int w) { m_contentWidth = w; placeContent(); }
    void setHintWidth   (int w) { if (w != m_hintWidth) { m_hintWidth = w; updateGeometry(); } }

    QSize sizeHint() const override { return QSize(m_hintWidth, minimumHeight()); }

protected:
    void resizeEvent(QResizeEvent *) override { placeContent(); }

private:
    void placeContent()
    {
        const int w = qMax(width(), m_contentWidth);
        m_content->setGeometry(width() - w, 0, w, height());
    }

    QWidget *m_content;
    int      m_contentWidth = 0;
    int      m_hintWidth    = 0;
};

class PlotMenu : public QWidget
{
    Q_OBJECT

public:
    explicit PlotMenu(QWidget *parent = nullptr);
    ~PlotMenu();

    const int getWatchChannelCount (void);

    // A watch command waits for its response (CLI hides those lines)
    bool waitsForResponse (void) const { return m_pendingResponses > 0; }

    // Plot areas in their own window return to the main window
    void closePopOuts (void);

    QPushButton *popOutButton (void) const { return m_popOutBtn; }
    const int WATCH_PARAM_MAX = 16;

protected:
    bool eventFilter (QObject *obj, QEvent *event) override;
    void resizeEvent (QResizeEvent *event) override;

private slots:
    void on_clearBtn_clicked    ();
    void on_startStopBtn_clicked();
    void on_settingsBtn_clicked ();
    void on_watchSaveBtn_clicked();
    void on_readWatchBtn_clicked();

    void onRedrawTimer           ();
    void onPanelMouseMove        (int panelIdx, QMouseEvent *event);
    void onPanelMousePress       (int panelIdx, QMouseEvent *event);
    void onChannelPanelChanged   (int channelRow, int panelIdx);

private:
    Ui::PlotMenu *ui;

    bool plotRunning = false;

    // ---- Multi-panel constants ----
    static constexpr int k_maxPanels = 5;

    // ---- Per-panel state ----
    struct PanelState
    {
        QCustomPlot          *plot             = nullptr;
        PopOutWindow         *window           = nullptr;   // Set while the plot is in its own window
        bool                  active           = false;
        bool                  autoYScale       = true;
        float                 yMin             = -3.0f;
        float                 yMax             =  3.0f;

        // C1 cursor items
        QCPItemLine          *crosshairLine    = nullptr;
        QCPItemText          *crosshairXLabel  = nullptr;
        QVector<QCPItemText*> crosshairTexts;

        // C2 cursor items (same style as C1; hidden when inactive)
        QCPItemLine          *c2Line           = nullptr;
        QCPItemText          *c2XLabel         = nullptr;
        QVector<QCPItemText*> c2Texts;

        // Intersection circles (one per channel; shown when C2 is active)
        QVector<QCPItemEllipse*> c1Circles;
        QVector<QCPItemEllipse*> c2Circles;

        // Shaded area between C1 and C2 (created at initPanel)
        QCPItemRect          *c2ShadedArea     = nullptr;

        // ΔT / ΔY delta annotation (top-left of axis rect; first channel on panel only)
        QCPItemText          *deltaLabel       = nullptr;
    };
    PanelState m_panels[k_maxPanels];

    // ---- Per-channel state ----
    enum class LineStyle { Solid, ThickSolid, Dashed };

    struct ChannelData
    {
        QCPGraph       *graph     = nullptr;  // owned by m_panels[panelIdx].plot; nullptr when unassigned
        int             panelIdx  = -1;       // -1 = unassigned
        QColor          color;                // signal line colour (user-adjustable)
        int             opacity   = 100;      // signal line and points opacity, % (user-adjustable)
        LineStyle       lineStyle = LineStyle::Solid;
        bool            showPoints = false;   // a dot at every sample (user-adjustable)
        QVector<double> dataX;
        QVector<double> dataY;
    };
    QVector<ChannelData> m_channels;

    // ---- Layout widgets ----
    QWidget      *m_plotArea          = nullptr;
    QVBoxLayout  *m_plotAreaLayout    = nullptr;
    QTableWidget *m_watchTable        = nullptr;
    QLabel       *m_streamLabel       = nullptr;   // Streaming / Stopped indicator
    QPushButton  *m_copyImageBtn      = nullptr;
    QString       m_fileDir;                       // Folder of last recording/import
    QPushButton  *m_recordBtn         = nullptr;
    QPushButton  *m_importBtn         = nullptr;
    QLabel       *m_recordLabel       = nullptr;   // Recording indicator, shown while recording
    QTimer       *m_recordTimer       = nullptr;   // Flushes the recording, updates its indicator
    StreamRecorder m_recorder;
    bool          m_recordInfoShown   = false;     // Record explanation shown once per session
    bool          m_portOpen          = false;
    bool          m_parametersLoaded  = false;     // Live plotting needs them
    int           m_streamTick        = 0;         // Redraw ticks, pulses the indicator dot
    int           m_drawnSampleCnt    = -1;        // sampleCnt at last redraw, -1: redraw needed
    QPushButton  *m_resetPlotsBtn     = nullptr;
    QPushButton  *m_popOutBtn         = nullptr;   // Takes the page into its own window (MainWindow)

    // ---- Collapsible, resizable sidebar ----
    QWidget              *m_plotCard         = nullptr;
    QWidget              *m_sidebar          = nullptr;
    PlotMenu_SidebarClip *m_sidebarClip      = nullptr;
    QWidget              *m_sidebarGrip      = nullptr;   // Left edge strip with the handle, dragged to resize
    QToolButton          *m_sidebarHandle    = nullptr;
    QVariantAnimation    *m_sidebarAnim      = nullptr;
    bool                  m_sidebarCollapsed = false;
    int                   m_sidebarWidth     = 0;         // Width dragged to (expanded), px
    bool                  m_gripDragging     = false;
    int                   m_gripStartX       = 0;         // Global x at drag start
    int                   m_gripStartWidth   = 0;         // Sidebar width at drag start
    void toggleSidebar       (void);
    void setSidebarResizable (void);
    void applySidebarWidth   (void);
    int  sidebarMaxWidth     (void) const;
    void popOutPanel         (int panelIdx);
    void returnPanel         (int panelIdx);
    void updateSidebarHandle (void);

    // ---- Redraw timer ----
    QTimer       *m_redrawTimer    = nullptr;

    // ---- View: the X axis is the stream time, s ----
    // Spans the live buffer does not hold come from the recording (being
    // written, or imported)
    StreamHistory m_history;
    bool          m_historyImported = false;
    bool          m_following      = true;      // Live: view ends at the newest sample
    double        m_viewSpan       = 30.0;      // View width while following, s
    QTimer       *m_viewTimer      = nullptr;   // Coalesces refreshes while dragging/zooming
    QPushButton  *m_followBtn      = nullptr;
    QSharedPointer<QCPAxisTicker>     m_secondsTicker;
    QSharedPointer<QCPAxisTickerTime> m_clockTicker;

    // ---- Stream time base ----
    // Within a run of samples (segment) time is the sample count times the
    // period; a segment after Stop/Run or a disconnect starts at the wall
    // clock, so pauses keep their length (and show as gaps)
    QElapsedTimer m_streamClock;                // Since the first sample after Clear
    double        m_lastT          = -1.0;      // Time of the newest sample, -1: none
    double        m_segStartT      = 0.0;
    qint64        m_segSamples     = 0;
    bool          m_inSegment      = false;
    double        m_recOrigin      = 0.0;       // Stream time of the recording start

    // ---- X-axis sync guard (prevents recursive rangeChanged cascade) ----
    bool          m_syncingAxes    = false;

    // ---- Cursor orientation mode ----
    enum class CursorMode { Vertical, Horizontal };
    CursorMode m_cursorMode = CursorMode::Vertical;

    void toggleCursorMode();

    // ---- Last known mouse position (for immediate cursor refresh on F-key toggle) ----
    int    m_lastHoveredPanel = -1;
    QPoint m_lastMousePanelPos;

    // ---- C2 cursor frozen state ----
    int    m_c1FrozenPanel = -1;    // panel index where C1 is frozen (-1 = not frozen)
    double m_c1FrozenX     = 0.0;   // normalised plot-coord X of frozen C1 (Vertical mode)
    double m_c1FrozenXAbs  = 0.0;   // absolute time (s) of frozen C1 (Vertical mode)
    double m_c1FrozenY     = 0.0;   // plot-coord Y of frozen C1 (Horizontal mode)

    // ---- Chart helpers ----
    void   initPanel                 (int panelIdx);
    void   applyPanelStyle           (int panelIdx);
    void   rebuildChannelGraph       (int channelIdx);
    void   applyChannelStyle         (int channelIdx);
    void   openChannelStyle          (int channelIdx, QPushButton *swatch);
    void   rebuildPanelCrosshair     (int panelIdx);
    void   updatePanelYAxis          (int panelIdx);
    void   hidePanelCrosshair        (int panelIdx);
    void   hideC2Cursor              (int panelIdx);
    void   updateDeltaLabel          (int panelIdx, double c2XAbs);
    double interpolateChannelY       (int channelIdx, double xAbs) const;
    void   updateChartSetup          ();
    void   clearChart                ();
    void   setPlotLiveMode           (bool live);
    void   updatePanelVisibility     (bool closeUnusedWindows = true);
    void   clearWatch                (void);
    void   updateWindowSamples       (void);
    void   updateStreamIndicator     (void);
    void   copyPlotImage             (void);
    void   refreshView               (void);
    void   scheduleViewRefresh       (void);
    void   appendLiveData            (QVector<QCPGraphData> &data, const ChannelData &ch, double lo, double hi,
                                      bool keepNaN, bool afterLo);
    void   setViewRange              (double lo, double hi);
    void   onViewRangeChanged        (const QCPRange &range);
    void   updateTimeAxis            (const QCPRange &range);
    void   followLive                (void);
    void   dropHistory               (void);
    QString timeText                 (double s) const;
    double nextSampleTime            (void);
    void   endStreamSegment          (void);
    void   resetTimeBase             (void);
    void   updateTableValues         (void);
    void   toggleRecording           (void);
    void   stopRecording             (const QString &error = QString());
    void   updateRecordIndicator     (void);
    void   updateControls            (void);
    bool   channelsLocked            (void);
    QByteArray streamCsvHeader       (void) const;
    void   importStream              (void);
    void   updatePanelYLabel         (int panelIdx);
    void   onResetPlotsClicked       ();

    // ---- Stream state ----
    int  sampleCnt     = 0;
    int  windowSamples = 600;      // Derived from windowS and watchPeriod
    int  windowS       = 30;       // Measurement window, s
    int  watchPeriod   = 50;

    // ---- Watched parameters ----
    // Own copies: PAR rebuilds its parameter list on every read
    QVector<Parameter> watchParams;

    // ---- Watch table setup ----
    void setupWatchTable ();

    // ---- Watch table helpers ----
    void clearTable              ();
    void appendWatchToTable      (const Parameter &par);
    void repaintTable            ();
    void showTable               ();
    void setTableItemBg          (const int row, const int col, const QColor color);
    void setTableRowBg           (const int row, const QColor color);
    void setTableItemFg          (const int row, const int col, const QColor color);
    void setTableRowFg           (const int row, const QColor color);
    void setTableItemFont        (const int row, const int col, const QFont font);
    void setTableRowFont         (const int row, const QFont font);
    void setTableValue           (const int row, const QString value);

    void tableRemoveButtonPressed();

    // ---- Device communication ----
    void sendWatchChannels   ();
    void sendWatchSampleRate (const int rate);
    void sendWatchStart      ();
    void sendWatchStop       ();

    Cli::CommandType cmdType = Cli::CommandType::Unknown;

    // Sent commands whose one-line response has not arrived yet. Start sends
    // three in a row, while cmdType only tracks the last one.
    int  m_pendingResponses = 0;
    void sendWatchCommand    (const QString &cmd);

    // ---- Button flash timers ----
    QTimer *watchSaveBtn_timer  = nullptr;
    QTimer *watchInfoBtn_timer  = nullptr;
    QTimer *startStopBtn_timer  = nullptr;

    void watchSaveBtnTimerExpire ();
    void watchInfoBtnTimerExpire ();
    void startStopBtnTimerExpire ();

    // ---- 16-colour palette (carried forward) ----
    const QVector<QColor> kPalette =
    {
        QColor(255,   0,   0),
        QColor(  0, 102, 255),
        QColor(255, 212,   0),
        QColor(255, 255, 255),
        QColor(  0, 204,   0),
        QColor(255,   0, 255),
        QColor(  0, 255, 255),
        QColor(255, 106,   0),
        QColor(128,   0, 255),
        QColor(204, 255,   0),
        QColor(255,  20, 147),
        QColor(  0, 191, 165),
        QColor(255, 193,   7),
        QColor( 63,  81, 181),
        QColor(127, 255,   0),
        QColor(255,  64,   0)
    };

////////////////////////////////////////////////////////////////////////////////
//  Signals / Slots  (public interface — unchanged)
////////////////////////////////////////////////////////////////////////////////
signals:
    void transmitCommand       (const QString &cmd);
    void printCommand          (const QString &text);
    void parameterAddedToWatch (Parameter * par);

    // Result of addToWatch (GuiCommonAddResult), for the PAR button flash
    void watchAddResult        (const QString &parId, const int result);
    void watchInfoRead         (const QString &parId);

public slots:
    void enableAllWidgets      ();
    void disableAllWidgets     ();
    void setParametersLoaded   (const bool loaded);
    void newLineReceived       (const QString &line);
    void newLineReceivedStream (const QString &line);
    void addToWatch            (Parameter * par);
};

#endif // PLOTMENU_H
