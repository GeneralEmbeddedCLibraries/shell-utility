// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ControlMenu.cpp
*@brief     Control menu: switches, sliders and values of device parameters
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup CONTROLMENU
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "ControlMenu.h"
#include "SettingsPopup.h"
#include "ToggleSwitch.h"
#include "GuiCommon.h"

#include <QContextMenuEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStyleOption>
#include <QTextStream>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Snap grid of the canvas in px
#define CONTROLMENU_GRID                ( 10 )

// Card sizes
#define CONTROLMENU_CARD_W              ( 240 )
#define CONTROLMENU_CARD_H              ( 100 )
#define CONTROLMENU_SLIDER_CARD_W       ( 360 )
#define CONTROLMENU_SLIDER_CARD_H       ( 130 )

// Slider card made wider at its right edge, up to this width
#define CONTROLMENU_SLIDER_CARD_MAX_W   ( 2000 )

// Right edge strip of a slider card that resizes it, in px
#define CONTROLMENU_RESIZE_EDGE         ( 8 )

// Slider steps for floats and wide integer ranges
#define CONTROLMENU_SLIDER_STEPS        ( 1000 )

// Integer ranges up to this many values get one slider step per value
#define CONTROLMENU_SLIDER_DIRECT_MAX   ( 100000 )

// Writes while a slider is dragged, at most one per this period
#define CONTROLMENU_SLIDER_SEND_MS      ( 150 )

// Card border after a write
#define CONTROLMENU_FLASH_MS            ( 500 )

// Live values read period
#define CONTROLMENU_LIVE_PERIOD_MS      ( 1000 )

// Furthest card position taken from an imported file, in px
#define CONTROLMENU_IMPORT_POS_MAX      ( 20000 )

// Import message: controls listed per reason, all of them in the details
#define CONTROLMENU_IMPORT_LIST_MAX     ( 10 )

////////////////////////////////////////////////////////////////////////////////
// Variables
////////////////////////////////////////////////////////////////////////////////

// Control type names in the exported file, by ControlType (as in the PAR menu)
static const QStringList g_controlTypeNames = { "Switch", "Slider", "Value" };

// Columns of the exported file
enum
{
    eCONTROL_COL_ID = 0,
    eCONTROL_COL_NAME,
    eCONTROL_COL_TYPE,
    eCONTROL_COL_X,
    eCONTROL_COL_Y,
    eCONTROL_COL_WIDTH,
    eCONTROL_COL_SLIDER_MIN,
    eCONTROL_COL_SLIDER_MAX,
};
static const QStringList g_controlColumns = { "ID", "Name", "Control", "X", "Y", "Width", "Slider min", "Slider max" };

/**
 *  One control of an imported file, checked against the device parameters
 */
struct ControlMenu_Import
{
    Parameter par;
    int       type     = eCONTROL_VALUE;
    QPoint    pos;
    int       width    = 0;
    bool      hasRange = false;
    double    lo       = 0.0;
    double    hi       = 0.0;
};

////////////////////////////////////////////////////////////////////////////////
// ControlCard
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ControlCard Constructor
*
* @param[in]    par     - Parameter (copy, ParMenu rebuilds its list on read)
* @param[in]    type    - Control type (ControlType)
* @param[in]    parent  - Canvas
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ControlCard::ControlCard(const Parameter &par, const int type, QWidget *parent)
    : QFrame(parent)
    , m_par(par)
    , m_type(type)
    , m_lo(par.getMin())
    , m_hi(par.getMax())
{
    setObjectName( "controlCard" );

    const bool slider = ( eCONTROL_SLIDER == type );

    QVBoxLayout *layout = new QVBoxLayout( this );
    layout->setContentsMargins( 12, 8, CONTROLMENU_RESIZE_EDGE, 10 );
    layout->setSpacing( 6 );

    // ---- Header: name, slider range and remove button ----
    m_name = new QLabel( this );
    m_name->setProperty( "ctrlName", true );

    m_removeBtn = new QPushButton( "✕", this );
    m_removeBtn->setProperty( "cardAction", true );
    m_removeBtn->setFixedSize( 22, 22 );
    m_removeBtn->setToolTip( "Remove from Control" );
    m_removeBtn->setCursor( Qt::ArrowCursor );
    connect( m_removeBtn, &QPushButton::clicked, this, [this]() { emit removeRequested( parId()); });

    QHBoxLayout *header = new QHBoxLayout();
    header->setSpacing( 4 );
    header->addWidget( m_name, 1 );

    if ( slider )
    {
        m_rangeBtn = new QPushButton( this );
        m_rangeBtn->setProperty( "cardAction", true );
        m_rangeBtn->setIconSize( QSize( 15, 15 ));
        m_rangeBtn->setFixedSize( 22, 22 );
        m_rangeBtn->setToolTip( "Slider range" );
        m_rangeBtn->setCursor( Qt::ArrowCursor );
        connect( m_rangeBtn, &QPushButton::clicked, this, &ControlCard::openRangePopup );
        header->addWidget( m_rangeBtn, 0, Qt::AlignTop );
    }

    header->addWidget( m_removeBtn, 0, Qt::AlignTop );
    layout->addLayout( header );

    // ---- Body ----
    if ( eCONTROL_SWITCH == type )
    {
        m_switch = new ToggleSwitch( this );
        m_state  = new QLabel( this );

        // clicked: only user changes, not setChecked() from device values
        connect( m_switch, &QAbstractButton::clicked, this, [this]( bool on )
        {
            emit writeRequested( parId(), m_par.toCliValue( on ? m_par.getMax() : m_par.getMin()));
        });

        QHBoxLayout *row = new QHBoxLayout();
        row->setSpacing( 10 );
        row->addWidget( m_switch );
        row->addWidget( m_state );
        row->addStretch( 1 );
        layout->addLayout( row );
    }
    else if ( eCONTROL_SLIDER == type )
    {
        m_slider = new QSlider( Qt::Horizontal, this );
        m_input  = new QLineEdit( this );
        m_input->setFixedWidth( 90 );
        m_input->setAlignment( Qt::AlignRight );

        QLabel *unit = new QLabel( m_par.getUnit(), this );
        unit->setProperty( "ctrlDim", true );

        m_minLabel = new QLabel( this );
        m_maxLabel = new QLabel( this );
        m_minLabel->setProperty( "ctrlDim", true );
        m_maxLabel->setProperty( "ctrlDim", true );

        m_sendTimer = new QTimer( this );
        m_sendTimer->setSingleShot( true );
        m_sendTimer->setInterval( CONTROLMENU_SLIDER_SEND_MS );
        connect( m_sendTimer, &QTimer::timeout, this, &ControlCard::sendPending );

        connect( m_slider, &QSlider::valueChanged, this, [this]( int pos )
        {
            if ( m_updating ) return;

            m_pending = fromSlider( pos );
            m_input->setText( m_par.formatValue( m_pending ));
            if ( !m_sendTimer->isActive()) m_sendTimer->start();
        });

        // Final value right away on release
        connect( m_slider, &QSlider::sliderReleased, this, [this]()
        {
            if ( m_sendTimer->isActive()) sendPending();
        });

        connect( m_input, &QLineEdit::returnPressed, this, [this]()
        {
            bool ok = false;
            double value = m_input->text().trimmed().toDouble( &ok );

            // Focus first: showValue() does not touch the text while typing
            m_input->clearFocus();

            if ( !ok )
            {
                flash( false );
                showValue();
                return;
            }

            // Out of range: nearest limit, integer types: nearest integer
            value = std::clamp( value, static_cast<double>( m_par.getMin()), static_cast<double>( m_par.getMax()));
            if ( isInteger()) value = std::round( value );

            m_input->setText( m_par.formatValue( value ));
            emit writeRequested( parId(), m_par.toCliValue( value ));
        });

        // Value above, the slider takes the whole width of the card
        QHBoxLayout *row = new QHBoxLayout();
        row->setSpacing( 8 );
        row->addWidget( m_input );
        row->addWidget( unit );
        row->addStretch( 1 );
        layout->addLayout( row );

        layout->addWidget( m_slider );

        QHBoxLayout *range = new QHBoxLayout();
        range->addWidget( m_minLabel );
        range->addStretch( 1 );
        range->addWidget( m_maxLabel );
        layout->addLayout( range );
    }
    else
    {
        m_valueText = new QLabel( this );
        m_valueText->setProperty( "ctrlValue", true );

        QLabel *unit = new QLabel( m_par.getUnit(), this );
        unit->setProperty( "ctrlDim", true );

        QHBoxLayout *row = new QHBoxLayout();
        row->setSpacing( 6 );
        row->addWidget( m_valueText );
        row->addWidget( unit, 0, Qt::AlignBottom );
        row->addStretch( 1 );
        layout->addLayout( row );
    }

    layout->addStretch( 1 );

    if ( slider )
    {
        // Height from the polished contents (stylesheet fonts and paddings)
        ensurePolished();
        setFixedHeight( qMax( CONTROLMENU_SLIDER_CARD_H, layout->sizeHint().height()));
        setMinimumWidth( CONTROLMENU_SLIDER_CARD_W );
        setMaximumWidth( CONTROLMENU_SLIDER_CARD_MAX_W );
        resize( CONTROLMENU_SLIDER_CARD_W, height());

        // Resize cursor at the right edge
        setMouseTracking( true );
    }
    else
    {
        setFixedSize( CONTROLMENU_CARD_W, CONTROLMENU_CARD_H );
    }

    // Grab anywhere except on the controls
    setCursor( Qt::OpenHandCursor );
    if ( m_switch ) m_switch->setCursor( Qt::PointingHandCursor );
    if ( m_slider ) m_slider->setCursor( Qt::ArrowCursor );
    if ( m_input  ) m_input->setCursor( Qt::IBeamCursor );

    m_flashTimer = new QTimer( this );
    m_flashTimer->setSingleShot( true );
    connect( m_flashTimer, &QTimer::timeout, this, [this]() { setFlash( "" ); });

    setParameter( par );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    User is operating the control: device values must not move it
*
* @return   true while a slider is dragged, its write pending or its value typed
*/
////////////////////////////////////////////////////////////////////////////////
bool ControlCard::isUserActive(void) const
{
    if ( m_slider )
    {
        return m_slider->isSliderDown() || m_sendTimer->isActive() || m_input->hasFocus();
    }
    return false;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set parameter definition (name, range) and its value
*
* @param[in]    par     - Parameter
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::setParameter(const Parameter &par)
{
    m_par   = par;
    m_value = par.getValueStr().toDouble();

    updateName();

    QString tip = QString( "<b>%1</b><br>ID %2" ).arg( par.getName().toHtmlEscaped(), par.getId());
    if ( eCONTROL_VALUE != m_type || par.getMax() > par.getMin())
    {
        tip += QString( " &middot; %1 .. %2 %3" ).arg( par.formatValue( par.getMin()),
                                                       par.formatValue( par.getMax()),
                                                       par.getUnit().toHtmlEscaped());
    }
    if ( !par.getDescribtion().isEmpty()) tip += "<br>" + par.getDescribtion().toHtmlEscaped();
    setToolTip( tip );

    if ( m_slider )
    {
        // Slider range kept within the (new) parameter range
        const double lo = std::clamp( m_lo, static_cast<double>( par.getMin()), static_cast<double>( par.getMax()));
        const double hi = std::clamp( m_hi, static_cast<double>( par.getMin()), static_cast<double>( par.getMax()));

        if ( lo < hi ) setSliderRange( lo, hi );
        else           setSliderRange( par.getMin(), par.getMax());
    }
    else
    {
        showValue();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameter name, elided to the card width
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::updateName(void)
{
    const int buttons = m_rangeBtn ? 2 : 1;

    // Elided in the stylesheet font, applied once polished
    m_name->ensurePolished();
    m_name->setText( m_name->fontMetrics().elidedText( m_par.getName(), Qt::ElideRight,
                                                       width() - 28 - buttons * 26 ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the range the slider covers
*
* @param[in]    lo  - Slider minimum, within the parameter range
* @param[in]    hi  - Slider maximum, within the parameter range
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::setSliderRange(const double lo, const double hi)
{
    m_lo = lo;
    m_hi = hi;

    m_updating = true;
    m_slider->setRange( 0, isDirectSlider() ? static_cast<int>( std::lround( m_hi - m_lo ))
                                            : CONTROLMENU_SLIDER_STEPS );
    m_slider->setValue( toSlider( m_value ));
    m_updating = false;

    m_minLabel->setText( m_par.formatValue( m_lo ));
    m_maxLabel->setText( m_par.formatValue( m_hi ));

    // Gear blue while the range is narrowed
    const bool narrowed = ( m_lo > m_par.getMin()) || ( m_hi < m_par.getMax());
    m_rangeBtn->setIcon( settingsIcon( narrowed ? GUICOMMON_BRAND_ACCENT_LIGHT : GUICOMMON_BRAND_GRAY_DIM ));

    showValue();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Slider minimum as written to a file
*
* @return   Number in full precision, empty for other controls
*/
////////////////////////////////////////////////////////////////////////////////
QString ControlCard::sliderMinStr(void) const
{
    return m_slider ? m_par.toCliValue( m_lo ) : QString();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Slider maximum as written to a file
*
* @return   Number in full precision, empty for other controls
*/
////////////////////////////////////////////////////////////////////////////////
QString ControlCard::sliderMaxStr(void) const
{
    return m_slider ? m_par.toCliValue( m_hi ) : QString();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the slider range from a file, cut to the parameter range
*
*           Nothing of it left within the parameter range: full range.
*
* @param[in]    lo  - Slider minimum
* @param[in]    hi  - Slider maximum, above the minimum
* @return       true when the range had to be changed
*/
////////////////////////////////////////////////////////////////////////////////
bool ControlCard::restoreSliderRange(double lo, double hi)
{
    if ( !m_slider ) return false;

    const double min = m_par.getMin();
    const double max = m_par.getMax();

    // The limits are floats: 0.1 in the file is the limit 0.1f, not outside it
    if ( static_cast<float>( lo ) == m_par.getMin()) lo = min;
    if ( static_cast<float>( hi ) == m_par.getMax()) hi = max;

    double newLo = std::clamp( lo, min, max );
    double newHi = std::clamp( hi, min, max );
    if ( isInteger())
    {
        newLo = std::round( newLo );
        newHi = std::round( newHi );
    }
    if ( newLo >= newHi )
    {
        newLo = min;
        newHi = max;
    }

    setSliderRange( newLo, newHi );
    return ( newLo != lo ) || ( newHi != hi );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Gear button: popup with the slider minimum and maximum
*
*           Both stay within the parameter range, integer types take whole
*           numbers. A pair with minimum not below maximum is not applied.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::openRangePopup(void)
{
    SettingsPopup *popup = new SettingsPopup( "Slider range", window());

    QLineEdit *minEdit = new QLineEdit( m_par.formatValue( m_lo ), popup->card());
    QLineEdit *maxEdit = new QLineEdit( m_par.formatValue( m_hi ), popup->card());
    for ( QLineEdit *edit : { minEdit, maxEdit })
    {
        edit->setAlignment( Qt::AlignRight );
        edit->setMinimumWidth( 120 );
    }

    const QString unit = m_par.getUnit().isEmpty() ? QString() : " " + m_par.getUnit();
    QLabel *limits = new QLabel( QString( "Parameter: %1 .. %2%3" ).arg( m_par.formatValue( m_par.getMin()),
                                                                         m_par.formatValue( m_par.getMax()),
                                                                         unit ), popup->card());
    limits->setProperty( "ctrlDim", true );

    QPushButton *fullBtn = new QPushButton( "Full range", popup->card());
    fullBtn->setProperty( "secondary", true );

    popup->addRow( "Min", minEdit );
    popup->addRow( "Max", maxEdit );
    popup->addRow( QString(), limits );
    popup->addRow( QString(), fullBtn );

    // Typed pair: limited to the parameter range, applied when valid
    auto apply = [this, minEdit, maxEdit]()
    {
        bool okLo = false, okHi = false;
        double lo = minEdit->text().trimmed().toDouble( &okLo );
        double hi = maxEdit->text().trimmed().toDouble( &okHi );

        if ( okLo )
        {
            lo = std::clamp( lo, static_cast<double>( m_par.getMin()), static_cast<double>( m_par.getMax()));
            if ( isInteger()) lo = std::round( lo );
            minEdit->setText( m_par.formatValue( lo ));
        }
        if ( okHi )
        {
            hi = std::clamp( hi, static_cast<double>( m_par.getMin()), static_cast<double>( m_par.getMax()));
            if ( isInteger()) hi = std::round( hi );
            maxEdit->setText( m_par.formatValue( hi ));
        }

        const bool valid = okLo && okHi && ( lo < hi );
        for ( QLineEdit *edit : { minEdit, maxEdit })
        {
            edit->setProperty( "invalid", !valid );
            edit->style()->unpolish( edit );
            edit->style()->polish( edit );
        }

        if ( valid ) setSliderRange( lo, hi );
    };

    connect( minEdit, &QLineEdit::editingFinished, this, apply );
    connect( maxEdit, &QLineEdit::editingFinished, this, apply );
    connect( fullBtn, &QPushButton::clicked, this, [minEdit, maxEdit, apply, this]()
    {
        minEdit->setText( m_par.formatValue( m_par.getMin()));
        maxEdit->setText( m_par.formatValue( m_par.getMax()));
        apply();
    });

    // Card removed meanwhile
    connect( this, &QObject::destroyed, popup, &QWidget::close );

    popup->showAt( m_rangeBtn );
    minEdit->setFocus();
    minEdit->selectAll();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    New device value of the parameter
*
* @param[in]    value   - Value as received from the device
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::setValue(const QString &value)
{
    bool ok = false;
    const double v = value.toDouble( &ok );
    if ( !ok ) return;

    m_value = v;
    showValue();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the current value in the control
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::showValue(void)
{
    if ( m_switch )
    {
        const bool on = ( m_value != m_par.getMin());
        m_switch->setChecked( on );
        m_state->setText( QString( "%1 (%2 %3)" ).arg( on ? "On" : "Off",
                                                       m_par.formatValue( m_value ),
                                                       m_par.getUnit()).trimmed().replace( " )", ")" ));
    }
    else if ( m_slider )
    {
        // The user's value stays while operating the slider
        if ( !m_slider->isSliderDown() && !m_sendTimer->isActive())
        {
            m_updating = true;
            m_slider->setValue( toSlider( m_value ));
            m_updating = false;
        }
        if ( !m_input->hasFocus()) m_input->setText( m_par.formatValue( m_value ));
    }
    else
    {
        m_valueText->setText( m_par.formatValue( m_value ));
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Send the slider value waiting in m_pending
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::sendPending(void)
{
    m_sendTimer->stop();
    emit writeRequested( parId(), m_par.toCliValue( m_pending ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Enable operating the control (port open)
*
* @param[in]    enabled - Enabled
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::setInputEnabled(const bool enabled)
{
    for ( QWidget *w : std::initializer_list<QWidget*>{ m_switch, m_slider, m_input })
    {
        if ( w ) w->setEnabled( enabled );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the result of a write on the card border
*
* @param[in]    ok  - Written (green) or failed (red)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::flash(const bool ok)
{
    setFlash( ok ? "ok" : "error" );
    m_flashTimer->start( CONTROLMENU_FLASH_MS );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the flash property and restyle the card
*
* @param[in]    state   - "ok", "error" or "" (none)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::setFlash(const char *state)
{
    setProperty( "flash", state );
    style()->unpolish( this );
    style()->polish( this );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameter has an integer type
*
* @return   true for integer types
*/
////////////////////////////////////////////////////////////////////////////////
bool ControlCard::isInteger(void) const
{
    return m_par.isInteger();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Slider has one step per integer value (small integer range)
*
* @return   true for one step per value
*/
////////////////////////////////////////////////////////////////////////////////
bool ControlCard::isDirectSlider(void) const
{
    return isInteger() && (( m_hi - m_lo ) <= CONTROLMENU_SLIDER_DIRECT_MAX );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameter value to slider position
*
* @param[in]    value   - Parameter value, outside the slider range at its end
* @return       Slider position
*/
////////////////////////////////////////////////////////////////////////////////
int ControlCard::toSlider(const double value) const
{
    const double span = m_hi - m_lo;
    if ( span <= 0.0 ) return 0;

    const double v = std::clamp( value, m_lo, m_hi );

    if ( isDirectSlider()) return static_cast<int>( std::lround( v - m_lo ));
    return static_cast<int>( std::lround(( v - m_lo ) / span * CONTROLMENU_SLIDER_STEPS ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Slider position to parameter value
*
* @param[in]    pos     - Slider position
* @return       Parameter value, whole number for integer types
*/
////////////////////////////////////////////////////////////////////////////////
double ControlCard::fromSlider(const int pos) const
{
    if ( isDirectSlider()) return m_lo + pos;

    const double value = m_lo + pos * ( m_hi - m_lo ) / CONTROLMENU_SLIDER_STEPS;
    return isInteger() ? std::round( value ) : value;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mouse press: start dragging
*
*           Presses on the switch, slider and value field are taken by them,
*           so this sees only presses on the name, labels and empty area.
*
* @param[in]    event   - Mouse event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::mousePressEvent(QMouseEvent *event)
{
    if (( Qt::LeftButton == event->button()) && atResizeEdge( event->position().toPoint()))
    {
        m_resizing     = true;
        m_resizeStartX = qRound( event->globalPosition().x());
        m_resizeStartW = width();
        raise();
        emit dragging( true );
        return;
    }

    if ( Qt::LeftButton == event->button())
    {
        m_dragging   = true;
        m_dragOffset = event->position().toPoint();
        setCursor( Qt::ClosedHandCursor );
        raise();
        emit dragging( true );
        return;
    }
    QFrame::mousePressEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mouse move: move the card, snapped to the grid
*
* @param[in]    event   - Mouse event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::mouseMoveEvent(QMouseEvent *event)
{
    if ( m_resizing )
    {
        // Right edge snapped to the grid
        const int dx    = qRound( event->globalPosition().x()) - m_resizeStartX;
        const int right = static_cast<int>( std::lround(( x() + m_resizeStartW + dx ) / double( CONTROLMENU_GRID ))) * CONTROLMENU_GRID;
        const int w     = std::clamp( right - x(), minimumWidth(), maximumWidth());

        if ( w != width())
        {
            resize( w, height());
            emit moved();
        }
        return;
    }

    if ( !m_dragging )
    {
        // Hover (mouse tracking, slider cards): resize cursor at the right edge
        if ( Qt::NoButton == event->buttons())
            setCursor( atResizeEdge( event->position().toPoint()) ? Qt::SizeHorCursor : Qt::OpenHandCursor );

        QFrame::mouseMoveEvent( event );
        return;
    }

    const QPoint pos = mapToParent( event->position().toPoint()) - m_dragOffset;
    const QPoint snapped( qMax( 0, static_cast<int>( std::lround( pos.x() / double( CONTROLMENU_GRID ))) * CONTROLMENU_GRID ),
                          qMax( 0, static_cast<int>( std::lround( pos.y() / double( CONTROLMENU_GRID ))) * CONTROLMENU_GRID ));

    if ( snapped != this->pos())
    {
        move( snapped );
        emit moved();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mouse release: end dragging
*
* @param[in]    event   - Mouse event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::mouseReleaseEvent(QMouseEvent *event)
{
    if ( m_resizing )
    {
        m_resizing = false;
        emit dragging( false );
        return;
    }

    if ( m_dragging )
    {
        m_dragging = false;
        setCursor( Qt::OpenHandCursor );
        emit dragging( false );
        return;
    }
    QFrame::mouseReleaseEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Right-click: remove
*
* @param[in]    event   - Context menu event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu menu( this );
    QAction *range  = m_rangeBtn ? menu.addAction( "Slider range..." ) : nullptr;
    QAction *remove = menu.addAction( "Remove from Control" );

    QAction *chosen = menu.exec( event->globalPos());

    if      ( nullptr == chosen ) return;
    else if ( chosen == range   ) openRangePopup();
    else if ( chosen == remove  ) emit removeRequested( parId());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Card resized (slider cards): name follows the width
*
* @param[in]    event   - Resize event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent( event );
    updateName();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint the card and, on slider cards, the resize grip at the right edge
*
* @param[in]    event   - Paint event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCard::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent( event );

    if ( !m_slider ) return;

    QPainter p( this );
    p.setRenderHint( QPainter::Antialiasing );
    p.setPen( Qt::NoPen );
    p.setBrush( GUICOMMON_BRAND_GRAY );

    const double x = width() - CONTROLMENU_RESIZE_EDGE / 2.0;
    for ( int i = -1; i <= 1; i++ )
    {
        p.drawEllipse( QPointF( x, height() / 2.0 + i * 5 ), 1.2, 1.2 );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Position is on the right edge strip that resizes a slider card
*
* @param[in]    pos     - Position in the card
* @return       true on the resize strip
*/
////////////////////////////////////////////////////////////////////////////////
bool ControlCard::atResizeEdge(const QPoint &pos) const
{
    return ( nullptr != m_slider ) && ( pos.x() >= width() - CONTROLMENU_RESIZE_EDGE );
}

////////////////////////////////////////////////////////////////////////////////
// ControlCanvas
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ControlCanvas Constructor
*
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ControlCanvas::ControlCanvas(QWidget *parent)
    : QWidget(parent)
{
    setObjectName( "controlCanvas" );
    setAttribute( Qt::WA_StyledBackground );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the snap grid (while a card is dragged)
*
* @param[in]    visible - Grid shown
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCanvas::setGridVisible(const bool visible)
{
    m_grid = visible;
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Hint shown on the empty canvas, kept the size of the canvas
*
* @param[in]    hint    - Hint label, child of the canvas
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCanvas::setHint(QLabel *hint)
{
    m_hint = hint;
    m_hint->setGeometry( rect());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Canvas resized (window size, cards moved): hint follows
*
*           The scroll area sizes the canvas to its visible area, so the
*           hint stays centred whatever the window size.
*
* @param[in]    event   - Resize event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCanvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent( event );
    if ( m_hint ) m_hint->setGeometry( rect());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Grow the canvas to the cards, so the scroll area can reach them all
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCanvas::updateExtent(void)
{
    QRect extent;
    for ( const ControlCard *card : findChildren<ControlCard*>( Qt::FindDirectChildrenOnly ))
    {
        extent |= card->geometry();
    }
    setMinimumSize( extent.right() + 2 * CONTROLMENU_GRID, extent.bottom() + 2 * CONTROLMENU_GRID );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint background and, while dragging, the grid dots
*
* @param[in]    event   - Paint event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlCanvas::paintEvent(QPaintEvent *event)
{
    (void) event;

    QPainter p( this );

    QStyleOption opt;
    opt.initFrom( this );
    style()->drawPrimitive( QStyle::PE_Widget, &opt, &p, this );

    if ( !m_grid ) return;

    p.setPen( QPen( QColor( 0x4a, 0x4a, 0x4d ), 2 ));
    for ( int y = 2 * CONTROLMENU_GRID; y < height(); y += 2 * CONTROLMENU_GRID )
    {
        for ( int x = 2 * CONTROLMENU_GRID; x < width(); x += 2 * CONTROLMENU_GRID )
        {
            p.drawPoint( x, y );
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
// ControlMenu
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ControlMenu Constructor
*
*           Layout built in code: toolbar card and the canvas card.
*
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ControlMenu::ControlMenu(QWidget *parent)
    : QWidget(parent)
{
    // ---- Toolbar card ----
    QGroupBox *toolbar = new QGroupBox( this );
    toolbar->setProperty( "card", true );

    QLabel *title = new QLabel( "Control", toolbar );
    title->setProperty( "cardTitle", true );

    m_liveSwitch = new ToggleSwitch( "Live values", toolbar );
    m_liveSwitch->setToolTip( "Read the shown values from the device every second" );

    m_exportBtn  = new QPushButton( "Export", toolbar );
    m_importBtn  = new QPushButton( "Import", toolbar );
    m_refreshBtn = new QPushButton( "Refresh", toolbar );
    m_clearBtn   = new QPushButton( "Clear", toolbar );
    m_exportBtn->setProperty( "secondary", true );
    m_importBtn->setProperty( "secondary", true );
    m_refreshBtn->setProperty( "secondary", true );
    m_clearBtn->setProperty( "secondary", true );
    m_exportBtn->setToolTip( "Save the controls and their layout to a CSV file" );
    m_importBtn->setToolTip( "Load controls from a CSV file, nothing is written to the device" );
    m_refreshBtn->setToolTip( "Read the values of all controls from the device" );
    m_clearBtn->setToolTip( "Remove all controls" );

    m_popOutBtn = createPopOutButton( toolbar );

    QHBoxLayout *toolbarLayout = new QHBoxLayout( toolbar );
    toolbarLayout->setContentsMargins( 16, 8, 12, 8 );
    toolbarLayout->setSpacing( 8 );
    toolbarLayout->addWidget( title );
    toolbarLayout->addStretch( 1 );
    toolbarLayout->addWidget( m_liveSwitch );
    toolbarLayout->addSpacing( 8 );
    toolbarLayout->addWidget( m_exportBtn );
    toolbarLayout->addWidget( m_importBtn );
    toolbarLayout->addWidget( m_refreshBtn );
    toolbarLayout->addWidget( m_clearBtn );
    toolbarLayout->addWidget( m_popOutBtn );

    // ---- Canvas card ----
    QGroupBox *canvasCard = new QGroupBox( this );
    canvasCard->setProperty( "card", true );

    m_canvas = new ControlCanvas();
    m_scroll = new QScrollArea( canvasCard );
    m_scroll->setObjectName( "controlScroll" );
    m_scroll->setFrameShape( QFrame::NoFrame );
    m_scroll->setWidgetResizable( true );
    m_scroll->setWidget( m_canvas );

    m_emptyHint = new QLabel( "Right-click a parameter in PAR and choose Add to Control.\n"
                              "Drag a control by its name to place it.", m_canvas );
    m_emptyHint->setProperty( "ctrlDim", true );
    m_emptyHint->setAlignment( Qt::AlignCenter );
    m_emptyHint->setWordWrap( true );
    m_canvas->setHint( m_emptyHint );

    QVBoxLayout *canvasLayout = new QVBoxLayout( canvasCard );
    canvasLayout->setContentsMargins( 4, 4, 4, 4 );
    canvasLayout->addWidget( m_scroll );

    QVBoxLayout *pageLayout = new QVBoxLayout( this );
    pageLayout->setContentsMargins( 24, 16, 24, 16 );
    pageLayout->setSpacing( 16 );
    pageLayout->addWidget( toolbar );
    pageLayout->addWidget( canvasCard, 1 );

    // ---- Behaviour ----
    m_liveTimer = new QTimer( this );
    m_liveTimer->setInterval( CONTROLMENU_LIVE_PERIOD_MS );
    connect( m_liveTimer, &QTimer::timeout, this, [this]() { requestValues( true ); });

    connect( m_liveSwitch, &QCheckBox::toggled, this, [this]( bool on )
    {
        if ( on && m_portOpen ) m_liveTimer->start();
        else                    m_liveTimer->stop();
    });

    connect( m_exportBtn,  &QPushButton::clicked, this, &ControlMenu::exportControls );
    connect( m_importBtn,  &QPushButton::clicked, this, &ControlMenu::importControls );
    connect( m_refreshBtn, &QPushButton::clicked, this, [this]() { requestValues( false ); });
    connect( m_clearBtn,   &QPushButton::clicked, this, [this]()
    {
        clearControls();
        emitControls();
    });

    disableAllWidgets();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Port opened - public slot
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::enableAllWidgets(void)
{
    m_portOpen = true;
    m_importBtn->setEnabled( true );
    m_refreshBtn->setEnabled( true );

    for ( ControlCard *card : std::as_const( m_cards )) card->setInputEnabled( true );
    if ( m_liveSwitch->isChecked()) m_liveTimer->start();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Port closed - public slot
*
*           Controls stay with their last values (device reset, tests without
*           the device), only their inputs are disabled until the port opens.
*           Export works on, Import needs the device.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::disableAllWidgets(void)
{
    m_portOpen = false;
    m_importBtn->setEnabled( false );
    m_refreshBtn->setEnabled( false );
    m_liveTimer->stop();

    // Writes in flight get no response any more
    m_writing.clear();
    for ( ControlCard *card : std::as_const( m_cards )) card->setInputEnabled( false );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Control types a parameter can have (PAR menu, Import)
*
*           Switch and slider write, so they need a read-write number with a
*           range; a switch an integer. Strings and byte arrays have none.
*
* @param[in]    par     - Parameter
* @param[in]    type    - Control type (ControlType)
* @return       true when the control works with the parameter
*/
////////////////////////////////////////////////////////////////////////////////
bool ControlMenu::isTypeAllowed(const Parameter &par, const int type)
{
    const bool writable = par.getAccess() && ( par.getMax() > par.getMin());

    switch ( type )
    {
        case eCONTROL_SWITCH: return par.isInteger() && writable;
        case eCONTROL_SLIDER: return par.isNumeric() && writable;
        case eCONTROL_VALUE:  return par.isNumeric();
        default:              return false;
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Icon of a control type for menus: a small drawing of the control
*
* @param[in]    type    - Control type (ControlType)
* @return       Icon
*/
////////////////////////////////////////////////////////////////////////////////
QIcon ControlMenu::typeIcon(const int type)
{
    QPixmap pix( 36, 36 );
    pix.fill( Qt::transparent );

    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing );

    const QPen line( GUICOMMON_BRAND_GRAY_LIGHT, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin );
    p.setPen( line );

    if ( eCONTROL_SWITCH == type )
    {
        // Switched on: knob at the right
        p.drawRoundedRect( QRectF( 2.5, 9.5, 31.0, 17.0 ), 8.5, 8.5 );
        p.setPen( Qt::NoPen );
        p.setBrush( GUICOMMON_BRAND_GRAY_LIGHT );
        p.drawEllipse( QPointF( 25.0, 18.0 ), 5.0, 5.0 );
    }
    else if ( eCONTROL_SLIDER == type )
    {
        p.drawLine( QPointF( 3.0, 18.0 ), QPointF( 33.0, 18.0 ));
        p.setPen( Qt::NoPen );
        p.setBrush( GUICOMMON_BRAND_GRAY_LIGHT );
        p.drawEllipse( QPointF( 14.0, 18.0 ), 7.0, 7.0 );
    }
    else
    {
        // Number on a display
        QFont font( GUICOMMON_FONT_FAMILY );
        font.setPixelSize( 17 );
        font.setBold( true );
        p.drawRoundedRect( QRectF( 2.5, 5.5, 31.0, 25.0 ), 4.0, 4.0 );
        p.setFont( font );
        p.drawText( QRectF( 2.0, 5.0, 32.0, 26.0 ), Qt::AlignCenter, "12" );
    }

    return QIcon( pix );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Add a control for a parameter (one per parameter) - public slot
*
*           Numbers only: a string or byte array has no control (PAR does
*           not offer it).
*
* @param[in]    par     - Parameter
* @param[in]    type    - Control type (ControlType)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::addControl(const Parameter &par, const int type)
{
    if ( !par.isNumeric()) return;

    // One control per parameter: a new type replaces the old one
    if ( m_cards.contains( par.getId())) removeControl( par.getId());

    ControlCard *card = new ControlCard( par, type, m_canvas );
    card->move( freePosition( card->size()));
    card->setInputEnabled( m_portOpen );
    card->show();

    connect( card, &ControlCard::writeRequested, this, [this]( const QString &parId, const QString &value )
    {
        m_writing.insert( parId );
        emit controlRequest( parId, value );
    });
    connect( card, &ControlCard::removeRequested, this, &ControlMenu::removeControl );
    // Canvas grows with the card and follows it while dragged
    connect( card, &ControlCard::moved, this, [this, card]()
    {
        m_canvas->updateExtent();
        m_scroll->ensureWidgetVisible( card, CONTROLMENU_GRID, CONTROLMENU_GRID );
    });
    connect( card, &ControlCard::dragging, m_canvas, &ControlCanvas::setGridVisible );

    m_cards.insert( par.getId(), card );
    m_canvas->updateExtent();
    updateEmptyState();
    emitControls();

    // Current device value
    if ( m_portOpen ) emit controlRequest( par.getId(), QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Remove the control of a parameter - public slot
*
* @param[in]    parId   - Parameter ID
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::removeControl(const QString &parId)
{
    ControlCard *card = m_cards.take( parId );
    if ( nullptr == card ) return;

    // Removed from its own signal (remove button), so deleted later
    card->hide();
    card->deleteLater();
    m_writing.remove( parId );

    m_canvas->updateExtent();
    updateEmptyState();
    emitControls();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parameters read again - public slot
*
*           Controls follow the new definitions. Controls of parameters the
*           device does not have stay (another device connected): the user
*           removes them. A control whose parameter is now a string or byte
*           array (another device) is removed: it cannot show that value.
*
* @param[in]    params  - Parameters
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::parametersLoaded(const QVector<Parameter> &params)
{
    m_params.clear();

    for ( const Parameter &par : params )
    {
        m_params.insert( par.getId(), par );

        ControlCard *card = m_cards.value( par.getId());
        if ( nullptr == card ) continue;

        if ( par.isNumeric()) card->setParameter( par );
        else                  removeControl( par.getId());
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Device value of a parameter read or written - public slot
*
* @param[in]    parId   - Parameter ID
* @param[in]    value   - Value as received
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::parameterValueChanged(const QString &parId, const QString &value)
{
    const auto par = m_params.find( parId );
    if ( par != m_params.end()) par->setValueStr( value );

    ControlCard *card = m_cards.value( parId );
    if ( nullptr == card ) return;

    card->setValue( value );
    if ( m_writing.remove( parId )) card->flash( true );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Read or write of a control failed - public slot
*
* @param[in]    parId   - Parameter ID
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::controlRequestFailed(const QString &parId)
{
    ControlCard *card = m_cards.value( parId );
    if ( nullptr == card ) return;

    m_writing.remove( parId );
    card->flash( false );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Export button: save the controls and their layout to a CSV file
*
*           Same file layout as the parameter export: info lines with '#', a
*           header row and one row per control. No parameter values.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::exportControls(void)
{
    if ( m_cards.isEmpty())
    {
        QMessageBox::information( this, "Export controls", "No controls to export. Add them from the PAR page first (Add to Control)." );
        return;
    }

    const QString name = GuiCommonExportFileName( "ctrl", "csv" );
    const QString path = QFileDialog::getSaveFileName( this, "Export controls", QDir( m_fileDir ).filePath( name ),
                                                       "CSV files (*.csv);;All files (*)" );
    if ( path.isEmpty()) return;

    m_fileDir = QFileInfo( path ).absolutePath();

    QFile file( path );

    if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ))
    {
        QMessageBox::warning( this, "Export controls", "Cannot write file:\n" + file.errorString());
        return;
    }

    // Row by row as on the canvas
    QList<ControlCard*> cards = m_cards.values();
    std::sort( cards.begin(), cards.end(), []( const ControlCard *a, const ControlCard *b )
    {
        return ( a->y() != b->y()) ? ( a->y() < b->y()) : ( a->x() < b->x());
    });

    QTextStream out( &file );
    out << "# Shell utility V" << APP_VERSION << " control export\n";
    out << "# Exported " << QDateTime::currentDateTime().toString( "yyyy-MM-dd HH:mm:ss" ) << "\n";
    out << "# Import takes the controls whose ID and Name match a parameter of the device\n";
    out << g_controlColumns.join( ',' ) << "\n";

    for ( const ControlCard *card : std::as_const( cards ))
    {
        const QStringList fields =
        {
            Parameter::csvField( card->parId()), Parameter::csvField( card->parName()),
            g_controlTypeNames.value( card->type()),
            QString::number( card->x()), QString::number( card->y()), QString::number( card->width()),
            card->sliderMinStr(), card->sliderMaxStr(),
        };

        out << fields.join( ',' ) << "\n";
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Import button: replace the controls with the ones of a CSV file
*
*           A control is taken only when the device has a parameter with the
*           same ID and name that can have this control type. All others are
*           discarded and listed, also slider ranges that had to be cut to
*           the parameter range, before anything on the page changes.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::importControls(void)
{
    if ( m_params.isEmpty())
    {
        QMessageBox::information( this, "Import controls", "Read the parameters from the device first (Read All on the PAR page)." );
        return;
    }

    const QString path = QFileDialog::getOpenFileName( this, "Import controls", m_fileDir,
                                                       "CSV files (*.csv);;All files (*)" );
    if ( path.isEmpty()) return;

    m_fileDir = QFileInfo( path ).absolutePath();

    QFile file( path );

    if ( !file.open( QIODevice::ReadOnly | QIODevice::Text ))
    {
        QMessageBox::warning( this, "Import controls", "Cannot read file:\n" + file.errorString());
        return;
    }

    QTextStream               in( &file );
    QList<int>                cols;         // Position of each column in the file
    QList<ControlMenu_Import> controls;
    QSet<QString>             ids;
    QStringList               discarded;
    QStringList               adjusted;
    int                       rows = 0;

    while ( !in.atEnd())
    {
        const QString line = in.readLine().trimmed();

        if ( line.isEmpty() || line.startsWith( '#' )) continue;

        QStringList fields;
        for ( const QString &field : Parameter::splitCsv( line )) fields.append( Parameter::csvUnquote( field ).trimmed());

        // Header row locates the columns
        if ( cols.isEmpty())
        {
            for ( const QString &column : g_controlColumns ) cols.append( fields.indexOf( column, 0, Qt::CaseInsensitive ));

            if ( cols.contains( -1 ))
            {
                QMessageBox::warning( this, "Import controls",
                                      "File is not a control export. It has no header row with the columns:\n" + g_controlColumns.join( ", " ));
                return;
            }
            continue;
        }

        rows++;

        const auto    cell     = [&]( int column ) { return fields.value( cols[column] ); };
        const QString id       = cell( eCONTROL_COL_ID );
        const QString name     = cell( eCONTROL_COL_NAME );
        const QString typeName = cell( eCONTROL_COL_TYPE );
        const QString label    = QString( "%1 (%2), %3" ).arg( id, name, typeName );

        ControlMenu_Import control;
        bool okX = false, okY = false, okW = false, okLo = true, okHi = true;
        control.type     = g_controlTypeNames.indexOf( typeName, 0, Qt::CaseInsensitive );
        control.pos      = QPoint( std::clamp( cell( eCONTROL_COL_X ).toInt( &okX ), 0, CONTROLMENU_IMPORT_POS_MAX ),
                                   std::clamp( cell( eCONTROL_COL_Y ).toInt( &okY ), 0, CONTROLMENU_IMPORT_POS_MAX ));
        control.width    = cell( eCONTROL_COL_WIDTH ).toInt( &okW );
        control.hasRange = ( eCONTROL_SLIDER == control.type );
        if ( control.hasRange )
        {
            control.lo = cell( eCONTROL_COL_SLIDER_MIN ).toDouble( &okLo );
            control.hi = cell( eCONTROL_COL_SLIDER_MAX ).toDouble( &okHi );
            okLo = okLo && std::isfinite( control.lo );
            okHi = okHi && std::isfinite( control.hi ) && ( control.lo < control.hi );
        }

        if (( control.type < 0 ) || !okX || !okY || !okW || !okLo || !okHi )
        {
            discarded.append( label + ": invalid row in the file" );
            continue;
        }

        const auto par = m_params.constFind( id );

        if ( par == m_params.constEnd())
        {
            discarded.append( label + ": not on the device" );
            continue;
        }
        if ( par->getName().trimmed() != name )
        {
            discarded.append( QString( "%1: this ID is \"%2\" on the device" ).arg( label, par->getName().trimmed()));
            continue;
        }
        if ( !isTypeAllowed( *par, control.type ))
        {
            discarded.append( label + ": not possible for this parameter" );
            continue;
        }
        if ( ids.contains( id ))
        {
            discarded.append( label + ": listed twice in the file" );
            continue;
        }

        control.par = *par;

        // Asked of a card that is never shown, so the message and the import agree
        if ( control.hasRange )
        {
            ControlCard probe( *par, control.type, nullptr );
            if ( probe.restoreSliderRange( control.lo, control.hi ))
            {
                adjusted.append( QString( "%1 (%2): %3 .. %4 changed to %5 .. %6" )
                                 .arg( id, name, cell( eCONTROL_COL_SLIDER_MIN ), cell( eCONTROL_COL_SLIDER_MAX ),
                                       probe.sliderMinStr(), probe.sliderMaxStr()));
            }
        }

        ids.insert( id );
        controls.append( control );
    }

    if ( cols.isEmpty() || ( 0 == rows ))
    {
        QMessageBox::warning( this, "Import controls", "File has no controls." );
        return;
    }

    // ---- Summary, the lists cut when long (then complete in the details) ----
    QString summary = QString( "%1 controls in the file.\n\n" ).arg( rows );
    summary += QString( "To import: %1\n" ).arg( controls.size());
    if ( !discarded.isEmpty()) summary += QString( "Discarded: %1\n" ).arg( discarded.size());
    if ( !adjusted.isEmpty())  summary += QString( "Adjusted: %1\n" ).arg( adjusted.size());

    QString details;
    bool    cut = false;

    const auto addList = [&]( const QString &title, const QStringList &list )
    {
        if ( list.isEmpty()) return;

        summary += "\n" + title + "\n" + list.mid( 0, CONTROLMENU_IMPORT_LIST_MAX ).join( "\n" ) + "\n";
        details += title + "\n" + list.join( "\n" ) + "\n\n";

        if ( list.size() > CONTROLMENU_IMPORT_LIST_MAX )
        {
            summary += QString( "... and %1 more (see details)\n" ).arg( list.size() - CONTROLMENU_IMPORT_LIST_MAX );
            cut      = true;
        }
    };
    addList( "Cannot be imported:", discarded );
    addList( "Slider range outside the parameter range:", adjusted );

    QMessageBox box( this );
    box.setWindowTitle( "Import controls" );
    box.setTextFormat( Qt::PlainText );     // Names come from the file
    if ( cut ) box.setDetailedText( details.trimmed());

    // A message box sizes itself from its buttons' minimum widths (see AboutMenu::askToUpdate)
    const auto fitButtons = [&box]()
    {
        for ( QAbstractButton *btn : box.buttons())
        {
            btn->ensurePolished();
            btn->setMinimumWidth( btn->sizeHint().width());
        }
    };

    if ( controls.isEmpty())
    {
        box.setIcon( QMessageBox::Warning );
        box.setText( summary + "\nNothing to import." );
        box.setStandardButtons( QMessageBox::Ok );
        box.setDefaultButton( QMessageBox::Ok );
        fitButtons();
        box.exec();
        return;
    }

    box.setIcon( discarded.isEmpty() ? QMessageBox::Question : QMessageBox::Warning );
    box.setText( summary + ( m_cards.isEmpty() ? "\nImport the controls?" : "\nReplace the current controls?" ));
    box.setStandardButtons( QMessageBox::Yes | QMessageBox::No );
    box.setDefaultButton( QMessageBox::Yes );
    fitButtons();
    if ( QMessageBox::Yes != box.exec()) return;

    clearControls();

    for ( const ControlMenu_Import &control : std::as_const( controls ))
    {
        addControl( control.par, control.type );

        ControlCard *card = m_cards.value( control.par.getId());
        if ( nullptr == card ) continue;

        if ( control.hasRange )
        {
            card->restoreSliderRange( control.lo, control.hi );
            card->resize( std::clamp( control.width, card->minimumWidth(), card->maximumWidth()), card->height());
        }
        card->move( control.pos );
    }

    m_canvas->updateExtent();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Remove all controls
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::clearControls(void)
{
    qDeleteAll( m_cards );
    m_cards.clear();
    m_writing.clear();

    m_canvas->updateExtent();
    updateEmptyState();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Read the values of all controls from the device
*
* @param[in]    onlyVisible - Only while the page is shown (live values)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::requestValues(const bool onlyVisible)
{
    if ( !m_portOpen ) return;
    if ( onlyVisible && !isVisible()) return;

    for ( const ControlCard *card : std::as_const( m_cards ))
    {
        if ( !card->isUserActive()) emit controlRequest( card->parId(), QString());
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show the hint on an empty canvas
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::updateEmptyState(void)
{
    m_emptyHint->setVisible( m_cards.isEmpty());
    m_clearBtn->setEnabled( !m_cards.isEmpty());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Tell ParMenu which parameters have a control
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ControlMenu::emitControls(void)
{
    emit controlsChanged( m_cards.keys());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Free spot for a new card: first one, row by row, that overlaps none
*
* @param[in]    size    - Card size
* @return       Top left position
*/
////////////////////////////////////////////////////////////////////////////////
QPoint ControlMenu::freePosition(const QSize &size) const
{
    const int step  = 2 * CONTROLMENU_GRID;
    const int width = qMax( m_scroll->viewport()->width(), size.width() + 2 * step );

    for ( int y = step; ; y += step )
    {
        for ( int x = step; x + size.width() <= width; x += step )
        {
            const QRect rect( QPoint( x, y ), size );
            bool free = true;

            for ( const ControlCard *card : std::as_const( m_cards ))
            {
                if ( card->geometry().adjusted( -CONTROLMENU_GRID, -CONTROLMENU_GRID,
                                                CONTROLMENU_GRID,  CONTROLMENU_GRID ).intersects( rect ))
                {
                    free = false;
                    break;
                }
            }

            if ( free ) return rect.topLeft();
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
