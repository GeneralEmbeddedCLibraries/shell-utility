// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      RemovableRow.h
*@brief     Button with a remove cross that slides in on hover
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup REMOVABLEROW_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef REMOVABLEROW_H
#define REMOVABLEROW_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>

class QPushButton;
class QVariantAnimation;

////////////////////////////////////////////////////////////////////////////////
// RemovableRow class
////////////////////////////////////////////////////////////////////////////////

/**
 *  One row of a list of buttons (CLI custom commands): the
 *  button, and on its right a remove cross (tableAction) that slides in while
 *  the mouse is at the right end of the row. The button makes room for it.
 *  The cross also works while the button is disabled.
 */
class RemovableRow : public QWidget
{
    Q_OBJECT

public:
    RemovableRow(QPushButton *button, const QString &removeToolTip, QWidget *parent = nullptr);
    ~RemovableRow();

    QPushButton *button      (void) const { return m_button; }
    void         setRemovable(bool removable);

signals:
    void removeClicked(void);

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    QPushButton       *m_button    = nullptr;
    QPushButton       *m_removeBtn = nullptr;
    QVariantAnimation *m_slide     = nullptr;   // Width of the cross
    bool               m_shown     = false;     // Cross slid in (or sliding)
    bool               m_removable = true;

    void updateSlide(void);
};

#endif // REMOVABLEROW_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
