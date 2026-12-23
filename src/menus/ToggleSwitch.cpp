// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ToggleSwitch.cpp
*@brief     Checkbox drawn as an animated on/off switch
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup TOGGLESWITCH
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "ToggleSwitch.h"

#include <QPainter>
#include <QVariantAnimation>
#include <QtMath>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Track size and knob gap to the track edge
#define TOGGLESWITCH_TRACK_W        ( 34.0 )
#define TOGGLESWITCH_TRACK_H        ( 18.0 )
#define TOGGLESWITCH_KNOB_MARGIN    ( 3.0 )

// Gap between track and text
#define TOGGLESWITCH_SPACING        ( 8 )

// Knob slide duration
#define TOGGLESWITCH_ANIM_MS        ( 120 )

// Track colours: gray when off, accent when on
constexpr QColor TOGGLESWITCH_OFF(          0x3c, 0x3c, 0x3c );
constexpr QColor TOGGLESWITCH_OFF_HOVER(    0x4a, 0x4a, 0x4a );
constexpr QColor TOGGLESWITCH_ON(           0x29, 0x7a, 0xa0 );
constexpr QColor TOGGLESWITCH_ON_HOVER(     0x35, 0x90, 0xb8 );
constexpr QColor TOGGLESWITCH_OFF_DISABLED( 0x2d, 0x2d, 0x2d );
constexpr QColor TOGGLESWITCH_ON_DISABLED(  0x1f, 0x41, 0x50 );

// Knob colours
constexpr QColor TOGGLESWITCH_KNOB_OFF(      0xc8, 0xc8, 0xc8 );
constexpr QColor TOGGLESWITCH_KNOB_ON(       0xff, 0xff, 0xff );
constexpr QColor TOGGLESWITCH_KNOB_DISABLED( 0x6a, 0x6a, 0x6c );

// Keyboard focus ring
constexpr QColor TOGGLESWITCH_FOCUS(         0x35, 0x90, 0xb8 );

////////////////////////////////////////////////////////////////////////////////
// Function prototypes
////////////////////////////////////////////////////////////////////////////////
static QColor ToggleSwitch_Blend(const QColor &from, const QColor &to, qreal ratio);

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Blend two colours
*
* @param[in]    from    - Colour at ratio 0.0
* @param[in]    to      - Colour at ratio 1.0
* @param[in]    ratio   - Blend ratio, 0.0 .. 1.0
* @return       Blended colour
*/
////////////////////////////////////////////////////////////////////////////////
static QColor ToggleSwitch_Blend(const QColor &from, const QColor &to, qreal ratio)
{
    return QColor::fromRgbF( from.redF()   + ( to.redF()   - from.redF())   * ratio,
                             from.greenF() + ( to.greenF() - from.greenF()) * ratio,
                             from.blueF()  + ( to.blueF()  - from.blueF())  * ratio );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Draw the switch right of its text (text right-aligned)
*
*           For switches stacked at a right edge (PAR tree toolbar): switches
*           and text ends line up. Default: switch left, text after it.
*
* @param[in]    right   - Switch on the right
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ToggleSwitch::setSwitchOnRight(const bool right)
{
    m_switchOnRight = right;
    update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Size of the switch track (without text)
*
* @return   Track size in px
*/
////////////////////////////////////////////////////////////////////////////////
QSizeF ToggleSwitch::trackSize(void)
{
    return QSizeF( TOGGLESWITCH_TRACK_W, TOGGLESWITCH_TRACK_H );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint a switch track with its knob
*
*           Also used where a switch is drawn without a widget (PAR tree
*           rows), so it looks the same everywhere.
*
* @param[in]    p           - Painter, antialiased
* @param[in]    track       - Track rectangle, trackSize()
* @param[in]    position    - Knob, 0.0 off .. 1.0 on
* @param[in]    enabled     - Enabled colours, else disabled ones
* @param[in]    hover       - Hover colours
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ToggleSwitch::paintSwitch(QPainter *p, const QRectF &track, const qreal position, const bool enabled, const bool hover)
{
    const qreal radius = track.height() / 2.0;

    // Track, colour follows the knob while it slides
    const QColor off = enabled ? ( hover ? TOGGLESWITCH_OFF_HOVER : TOGGLESWITCH_OFF ) : TOGGLESWITCH_OFF_DISABLED;
    const QColor on  = enabled ? ( hover ? TOGGLESWITCH_ON_HOVER  : TOGGLESWITCH_ON  ) : TOGGLESWITCH_ON_DISABLED;

    p->save();
    p->setPen( Qt::NoPen );
    p->setBrush( ToggleSwitch_Blend( off, on, position ));
    p->drawRoundedRect( track, radius, radius );

    // Knob
    const qreal d    = track.height() - 2.0 * TOGGLESWITCH_KNOB_MARGIN;
    const qreal x    = track.left() + TOGGLESWITCH_KNOB_MARGIN
                     + position * ( track.width() - 2.0 * TOGGLESWITCH_KNOB_MARGIN - d );
    const QColor knob = enabled ? ToggleSwitch_Blend( TOGGLESWITCH_KNOB_OFF, TOGGLESWITCH_KNOB_ON, position )
                                : TOGGLESWITCH_KNOB_DISABLED;

    p->setBrush( knob );
    p->drawEllipse( QRectF( x, track.top() + TOGGLESWITCH_KNOB_MARGIN, d, d ));
    p->restore();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ToggleSwitch Constructor
*
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ToggleSwitch::ToggleSwitch(QWidget *parent)
    : QCheckBox(parent)
{
    init();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ToggleSwitch Constructor with text
*
* @param[in]    text    - Text right of the switch
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ToggleSwitch::ToggleSwitch(const QString &text, QWidget *parent)
    : QCheckBox(text, parent)
{
    init();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set up knob animation and pointer cursor
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ToggleSwitch::init(void)
{
    setCursor( Qt::PointingHandCursor );

    m_anim = new QVariantAnimation( this );
    m_anim->setDuration( TOGGLESWITCH_ANIM_MS );
    m_anim->setEasingCurve( QEasingCurve::InOutCubic );

    connect( m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value)
    {
        m_position = value.toReal();
        update();
    });

    connect( this, &QAbstractButton::toggled, this, &ToggleSwitch::moveKnob );

    m_position = isChecked() ? 1.0 : 0.0;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Move knob to the checked state
*
* @note     Slides only while shown, state set before showing (e.g. from
*           setupUi or settings) is applied right away.
*
* @param[in]    checked - New checked state
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ToggleSwitch::moveKnob(bool checked)
{
    const qreal target = checked ? 1.0 : 0.0;

    m_anim->stop();

    if ( isVisible())
    {
        m_anim->setStartValue( m_position );
        m_anim->setEndValue( target );
        m_anim->start();
    }
    else
    {
        m_position = target;
        update();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Preferred size: track plus text
*
* @return   Size hint
*/
////////////////////////////////////////////////////////////////////////////////
QSize ToggleSwitch::sizeHint(void) const
{
    const QFontMetrics fm = fontMetrics();

    int w = qCeil( TOGGLESWITCH_TRACK_W ) + 2;

    if ( !text().isEmpty())
    {
        w += TOGGLESWITCH_SPACING + fm.horizontalAdvance( text());
    }

    return QSize( w, qMax( qCeil( TOGGLESWITCH_TRACK_H ), fm.height()) + 4 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Minimum size: same as preferred, text is never cut
*
* @return   Minimum size hint
*/
////////////////////////////////////////////////////////////////////////////////
QSize ToggleSwitch::minimumSizeHint(void) const
{
    return sizeHint();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Whole widget (track and text) toggles on click
*
* @param[in]    pos     - Click position
* @return       true if position is inside the widget
*/
////////////////////////////////////////////////////////////////////////////////
bool ToggleSwitch::hitButton(const QPoint &pos) const
{
    return rect().contains( pos );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mouse entered - lighten track
*
* @param[in]    event   - Enter event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ToggleSwitch::enterEvent(QEnterEvent *event)
{
    m_hover = true;
    update();
    QCheckBox::enterEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mouse left - restore track
*
* @param[in]    event   - Leave event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ToggleSwitch::leaveEvent(QEvent *event)
{
    m_hover = false;
    update();
    QCheckBox::leaveEvent( event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paint track, knob and text
*
* @param[in]    event   - Paint event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ToggleSwitch::paintEvent(QPaintEvent *event)
{
    (void) event;

    QPainter p( this );
    p.setRenderHint( QPainter::Antialiasing );

    const bool   enabled = isEnabled();
    const qreal  trackX  = m_switchOnRight ? ( width() - 1.0 - TOGGLESWITCH_TRACK_W ) : 1.0;
    const QRectF track( QPointF( trackX, ( height() - TOGGLESWITCH_TRACK_H ) / 2.0 ), trackSize());
    const qreal  radius  = TOGGLESWITCH_TRACK_H / 2.0;

    paintSwitch( &p, track, m_position, enabled, enabled && m_hover );

    // Focus ring only for keyboard focus, not after a mouse click
    if ( hasFocus() && window()->testAttribute( Qt::WA_KeyboardFocusChange ))
    {
        p.setBrush( Qt::NoBrush );
        p.setPen( QPen( TOGGLESWITCH_FOCUS, 1.0 ));
        p.drawRoundedRect( track.adjusted( -1.5, -1.5, 1.5, 1.5 ), radius + 1.5, radius + 1.5 );
    }

    // Text, font and colour (incl. disabled) from the stylesheet
    if ( !text().isEmpty())
    {
        // Switch on the right: text right-aligned before it
        const QRect textRect = m_switchOnRight
                             ? rect().adjusted( 0, 0, -( qCeil( TOGGLESWITCH_TRACK_W ) + 1 + TOGGLESWITCH_SPACING ), 0 )
                             : rect().adjusted( qCeil( track.right()) + TOGGLESWITCH_SPACING, 0, 0, 0 );
        const Qt::Alignment align = m_switchOnRight ? Qt::AlignRight : Qt::AlignLeft;

        p.setFont( font());
        p.setPen( palette().color( foregroundRole()));
        p.drawText( textRect, align | Qt::AlignVCenter | Qt::TextSingleLine, text());
    }
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
