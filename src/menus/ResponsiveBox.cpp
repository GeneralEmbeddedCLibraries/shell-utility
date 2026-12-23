// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ResponsiveBox.cpp
*@brief     Container placing its children side by side or stacked by width
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup RESPONSIVEBOX
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "ResponsiveBox.h"

#include <QBoxLayout>
#include <QResizeEvent>

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ResponsiveBox Constructor
*
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ResponsiveBox::ResponsiveBox(QWidget *parent)
    : QWidget(parent)
{
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set width at which children switch to side-by-side layout
*
* @param[in]    px  - Breakpoint width in pixels
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ResponsiveBox::setBreakpoint(int px)
{
    m_breakpoint = px;
    updateDirection();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Re-evaluate layout direction on resize
*
* @param[in]    event   - Resize event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ResponsiveBox::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent( event );
    updateDirection();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Switch layout direction according to current width
*
*           Stretch factors only make sense along the side-by-side axis;
*           when stacked they would spread cards vertically, so they are
*           cleared and restored on the way back.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ResponsiveBox::updateDirection()
{
    QBoxLayout *box = qobject_cast<QBoxLayout*>( layout());

    if ( nullptr == box )
        return;

    // Stretch factors as defined in the .ui file (captured once)
    if ( m_stretch.isEmpty())
    {
        for ( int i = 0; i < box->count(); i++ )
            m_stretch.append( box->stretch( i ));
    }

    const bool                 wide      = ( width() >= m_breakpoint );
    const QBoxLayout::Direction direction = wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;

    if ( box->direction() == direction )
        return;

    box->setDirection( direction );

    for ( int i = 0; i < box->count() && i < m_stretch.size(); i++ )
        box->setStretch( i, wide ? m_stretch[i] : 0 );

    // Size hint changed (stacked is much taller) - let the parent re-layout
    updateGeometry();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
