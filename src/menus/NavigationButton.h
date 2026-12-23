// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      NavigationButton.h
*@brief     Page button of the navigation column, an icon
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup NAVIGATIONBUTTON_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef NAVIGATIONBUTTON_H
#define NAVIGATIONBUTTON_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QPixmap>
#include <QPushButton>

////////////////////////////////////////////////////////////////////////////////
// NavigationButton class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Used in MainWindow.ui as a promoted QPushButton.
 *
 *  Draws a line icon: dim, white under the mouse, and white on a rounded tile
 *  while its page is shown. A badge at the lower right shows a count or a dot.
 */
class NavigationButton : public QPushButton
{
    Q_OBJECT

public:
    explicit NavigationButton(QWidget *parent = nullptr);

    QSize sizeHint          (void) const override;
    QSize minimumSizeHint   (void) const override;

    void setPage    (const QString &iconFile, const QString &name);
    void setActive  (const bool active);
    void setCount   (const int count);
    void setDot     (const bool shown);

protected:
    void paintEvent (QPaintEvent *event) override;

private:
    QPixmap m_icon;             // White, tinted when drawn
    bool    m_active = false;
    int     m_count  = 0;
    bool    m_dot    = false;
};

#endif // NAVIGATIONBUTTON_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
