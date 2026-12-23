// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ResponsiveBox.h
*@brief     Container placing its children side by side or stacked by width
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup RESPONSIVEBOX_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef RESPONSIVEBOX_H
#define RESPONSIVEBOX_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QList>

////////////////////////////////////////////////////////////////////////////////
// ResponsiveBox class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Used in .ui files as a promoted QWidget holding a QHBoxLayout.
 *
 *  At least `breakpoint` px wide the children are laid out left-to-right
 *  using the layout stretch factors from the .ui file; narrower they are
 *  stacked top-to-bottom without stretch.
 */
class ResponsiveBox : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int breakpoint READ breakpoint WRITE setBreakpoint)

public:
    explicit ResponsiveBox(QWidget *parent = nullptr);

    int  breakpoint     (void) const { return m_breakpoint; }
    void setBreakpoint  (int px);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    int         m_breakpoint = 1100;
    QList<int>  m_stretch;      // Side-by-side stretch factors

    void updateDirection(void);
};

#endif // RESPONSIVEBOX_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
