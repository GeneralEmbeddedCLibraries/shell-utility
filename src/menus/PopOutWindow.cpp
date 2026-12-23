// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      PopOutWindow.cpp
*@brief     Separate window that holds a page or a plot taken out of the main window
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup POPOUTWINDOW
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "PopOutWindow.h"

#include <QCloseEvent>
#include <QIcon>
#include <QVBoxLayout>

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    PopOutWindow Constructor
*
*           Has no parent, so it gets its own taskbar entry and can be moved
*           to another monitor independently of the main window.
*
* @param[in]    content - Widget to show, it is moved into this window
* @param[in]    title   - Window title after "Shell utility - "
* @param[in]    margin  - Space around the content in px
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
PopOutWindow::PopOutWindow(QWidget *content, const QString &title, const int margin)
    : QWidget(nullptr, Qt::Window)
{
    setObjectName( "popOutWindow" );
    setAttribute( Qt::WA_StyledBackground );
    setWindowTitle( QString( "Shell utility - %1" ).arg( title ));
    setWindowIcon( QIcon( ":/icons/app_icon.png" ));

    QVBoxLayout *layout = new QVBoxLayout( this );
    layout->setContentsMargins( margin, margin, margin, margin );
    layout->addWidget( content );

    content->show();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Window closed (close button or by the owner)
*
* @param[in]    event   - Close event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PopOutWindow::closeEvent(QCloseEvent *event)
{
    emit closed();
    event->accept();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
