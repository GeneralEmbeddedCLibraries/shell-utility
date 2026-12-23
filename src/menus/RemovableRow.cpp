// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      RemovableRow.cpp
*@brief     Button with a remove cross that slides in on hover
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup REMOVABLEROW
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "RemovableRow.h"

#include <QCursor>
#include <QEvent>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVariantAnimation>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Remove cross: width when shown, slide in/out time, and the width at the
// right end of the row that shows it on hover
#define REMOVABLEROW_REMOVE_BTN_W       ( 28 )
#define REMOVABLEROW_REMOVE_SLIDE_MS    ( 150 )
#define REMOVABLEROW_REMOVE_HOVER_W     ( 40 )

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup REMOVABLEROW_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    RemovableRow Constructor
*
* @param[in]    button          - Button of the row, the row takes it over
* @param[in]    removeToolTip   - Tooltip of the remove cross
* @param[in]    parent          - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
RemovableRow::RemovableRow(QPushButton *button, const QString &removeToolTip, QWidget *parent)
    : QWidget(parent)
    , m_button(button)
{
    QHBoxLayout *row = new QHBoxLayout( this );
    row->setContentsMargins( 0, 0, 0, 0 );
    row->setSpacing( 0 );

    m_button->setMouseTracking( true );

    m_removeBtn = new QPushButton( QString::fromUtf8( "✕" ), this );
    m_removeBtn->setProperty( "tableAction", true );
    m_removeBtn->setFixedSize( 0, 24 );
    m_removeBtn->setToolTip( removeToolTip );

    m_slide = new QVariantAnimation( this );
    m_slide->setDuration( REMOVABLEROW_REMOVE_SLIDE_MS );
    m_slide->setEasingCurve( QEasingCurve::OutCubic );
    connect( m_slide, &QVariantAnimation::valueChanged, m_removeBtn, [this](const QVariant &width)
    {
        m_removeBtn->setFixedWidth( width.toInt());
    });

    connect( m_removeBtn, &QPushButton::clicked, this, &RemovableRow::removeClicked );

    row->addWidget( m_button, 1 );
    row->addWidget( m_removeBtn );

    // Mouse moves over the button, onto the cross and out of the row
    installEventFilter( this );
    m_button->installEventFilter( this );
    m_removeBtn->installEventFilter( this );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    RemovableRow Destructor
*
* @note     Unwatched first: deleting the children under the mouse sends
*           Leave events to the half destroyed row (that crashed).
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
RemovableRow::~RemovableRow()
{
    removeEventFilter( this );
    m_button->removeEventFilter( this );
    m_removeBtn->removeEventFilter( this );
    m_slide->stop();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Allow removing (the cross is shown on hover) or not
*
* @param[in]    removable   - Cross shown on hover
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void RemovableRow::setRemovable(bool removable)
{
    m_removable = removable;
    updateSlide();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Show or hide the remove cross as the mouse moves over the row
*
* @param[in]    obj     - Watched object
* @param[in]    event   - Event
* @return       false, the event is passed on
*/
////////////////////////////////////////////////////////////////////////////////
bool RemovableRow::eventFilter(QObject *obj, QEvent *event)
{
    const QEvent::Type type = event->type();

    if (( QEvent::Enter == type ) || ( QEvent::Leave == type ) || ( QEvent::MouseMove == type ))
        updateSlide();

    return QWidget::eventFilter( obj, event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Slide the remove cross in while the mouse is at the right end of
*           the row, out otherwise
*
*           The hover area is measured on the row, not the button, so it
*           stays put while the button makes room for the cross.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void RemovableRow::updateSlide(void)
{
    const QPoint pos  = mapFromGlobal( QCursor::pos());
    const bool   show = m_removable
                     && rect().contains( pos )
                     && ( pos.x() >= width() - REMOVABLEROW_REMOVE_HOVER_W );

    if ( show == m_shown ) return;
    m_shown = show;

    // From the current width, so a quick in/out turns back smoothly
    m_slide->stop();
    m_slide->setStartValue( m_removeBtn->width());
    m_slide->setEndValue( show ? REMOVABLEROW_REMOVE_BTN_W : 0 );
    m_slide->start();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
