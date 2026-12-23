// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ControlMenu.h
*@brief     Control menu: switches, sliders and values of device parameters
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup CONTROLMENU_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef CONTROLMENU_H
#define CONTROLMENU_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QFrame>
#include <QHash>
#include <QIcon>
#include <QSet>
#include <QTimer>

#include "core/Parameter.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QSlider;
class ToggleSwitch;

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 *  Control widget types (PAR right-click "Add to Control")
 */
enum ControlType
{
    eCONTROL_SWITCH = 0,    /**< Integer parameter: off = min, on = max */
    eCONTROL_SLIDER,        /**< Number between min and max */
    eCONTROL_VALUE,         /**< Read-only display */
};

////////////////////////////////////////////////////////////////////////////////
// ControlCard class
////////////////////////////////////////////////////////////////////////////////

/**
 *  One control on the canvas. Shows the device value and asks for writes;
 *  the writes themselves go through ParMenu. Dragged by its name or any
 *  empty area (the switch, slider and value field keep working). A slider
 *  card is made wider at its right edge, and its gear button narrows the
 *  slider range within the parameter range for finer steps.
 */
class ControlCard : public QFrame
{
    Q_OBJECT

public:
    ControlCard(const Parameter &par, const int type, QWidget *parent);

    QString parId          (void) const { return m_par.getId(); }
    int     type           (void) const { return m_type; }
    bool    isUserActive   (void) const;
    QString parName        (void) const { return m_par.getName(); }
    QString sliderMinStr   (void) const;
    QString sliderMaxStr   (void) const;
    bool    restoreSliderRange (double lo, double hi);

    void setParameter      (const Parameter &par);
    void setValue          (const QString &value);
    void setInputEnabled   (const bool enabled);
    void flash             (const bool ok);

signals:
    void writeRequested    (const QString &parId, const QString &value);
    void removeRequested   (const QString &parId);
    void moved             (void);
    void dragging          (const bool active);

protected:
    void mousePressEvent   (QMouseEvent *event) override;
    void mouseMoveEvent    (QMouseEvent *event) override;
    void mouseReleaseEvent (QMouseEvent *event) override;
    void contextMenuEvent  (QContextMenuEvent *event) override;
    void resizeEvent       (QResizeEvent *event) override;
    void paintEvent        (QPaintEvent *event) override;

private:
    Parameter m_par;
    int       m_type;
    double    m_value    = 0.0;
    double    m_pending  = 0.0;     // Slider value waiting to be sent
    double    m_lo       = 0.0;     // Slider range, within the parameter range
    double    m_hi       = 0.0;
    bool      m_updating = false;   // Slider set from the device, not by the user
    bool      m_dragging = false;
    QPoint    m_dragOffset;
    bool      m_resizing = false;   // Right edge dragged (slider cards)
    int       m_resizeStartX = 0;   // Global x at resize start
    int       m_resizeStartW = 0;   // Width at resize start

    QLabel       *m_name      = nullptr;
    QPushButton  *m_rangeBtn  = nullptr;    // Slider: range popup
    QPushButton  *m_removeBtn = nullptr;
    ToggleSwitch *m_switch    = nullptr;
    QLabel       *m_state     = nullptr;    // Switch: On/Off text
    QSlider      *m_slider    = nullptr;
    QLineEdit    *m_input     = nullptr;    // Slider: typed value
    QLabel       *m_minLabel  = nullptr;
    QLabel       *m_maxLabel  = nullptr;
    QLabel       *m_valueText = nullptr;    // Value: big number
    QTimer       *m_sendTimer = nullptr;    // Slider writes while dragging
    QTimer       *m_flashTimer = nullptr;

    bool   isInteger      (void) const;
    bool   isDirectSlider (void) const;
    int    toSlider       (const double value) const;
    double fromSlider     (const int pos) const;
    void   showValue      (void);
    void   sendPending    (void);
    void   setFlash       (const char *state);
    void   updateName     (void);
    void   setSliderRange (const double lo, const double hi);
    void   openRangePopup (void);
    bool   atResizeEdge   (const QPoint &pos) const;
};

////////////////////////////////////////////////////////////////////////////////
// ControlCanvas class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Free area holding the control cards. Grows with the cards (scrolls) and
 *  shows a snap grid in edit mode.
 */
class ControlCanvas : public QWidget
{
public:
    explicit ControlCanvas(QWidget *parent = nullptr);

    void setGridVisible (const bool visible);
    void setHint        (QLabel *hint);
    void updateExtent   (void);

protected:
    void paintEvent   (QPaintEvent *event) override;
    void resizeEvent  (QResizeEvent *event) override;

private:
    bool    m_grid = false;
    QLabel *m_hint = nullptr;   // Empty canvas hint, fills the canvas
};

////////////////////////////////////////////////////////////////////////////////
// ControlMenu class
////////////////////////////////////////////////////////////////////////////////

class ControlMenu : public QWidget
{
    Q_OBJECT

public:
    explicit ControlMenu(QWidget *parent = nullptr);

    QPushButton *popOutButton (void) const { return m_popOutBtn; }

    static bool  isTypeAllowed (const Parameter &par, const int type);
    static QIcon typeIcon      (const int type);

public slots:
    void enableAllWidgets      (void);
    void disableAllWidgets     (void);
    void addControl            (const Parameter &par, const int type);
    void removeControl         (const QString &parId);
    void parametersLoaded      (const QVector<Parameter> &params);
    void parameterValueChanged (const QString &parId, const QString &value);
    void controlRequestFailed  (const QString &parId);

signals:
    // Empty value: read the parameter, otherwise write it
    void controlRequest        (const QString &parId, const QString &value);
    void controlsChanged       (const QStringList &parIds);

private:
    QHash<QString, ControlCard*> m_cards;
    QSet<QString>                m_writing;     // Writes waiting for their response
    QHash<QString, Parameter>    m_params;      // Last read from the device, for Import
    QString                      m_fileDir;     // Folder of last export/import

    ControlCanvas *m_canvas      = nullptr;
    QScrollArea   *m_scroll      = nullptr;
    QLabel        *m_emptyHint   = nullptr;
    ToggleSwitch  *m_liveSwitch  = nullptr;
    QPushButton   *m_exportBtn   = nullptr;
    QPushButton   *m_importBtn   = nullptr;
    QPushButton   *m_refreshBtn  = nullptr;
    QPushButton   *m_clearBtn    = nullptr;
    QPushButton   *m_popOutBtn   = nullptr;
    QTimer        *m_liveTimer   = nullptr;
    bool           m_portOpen    = false;

    void   exportControls   (void);
    void   importControls   (void);
    void   clearControls    (void);
    void   requestValues    (const bool onlyVisible);
    void   updateEmptyState (void);
    void   emitControls     (void);
    QPoint freePosition     (const QSize &size) const;
};

#endif // CONTROLMENU_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
