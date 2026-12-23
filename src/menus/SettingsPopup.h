// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      SettingsPopup.h
*@brief     Small card with settings that pops up below a button
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup SETTINGSPOPUP_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef SETTINGSPOPUP_H
#define SETTINGSPOPUP_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QFrame>

class QGridLayout;
class QGroupBox;

////////////////////////////////////////////////////////////////////////////////
// SettingsPopup class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Popup window (closes on a click outside or Esc, deletes itself) holding a
 *  card with a title and rows of name and field (CTRL slider range, PLOT
 *  signal style). Changes are applied by the fields' own signals.
 */
class SettingsPopup : public QFrame
{
    Q_OBJECT

public:
    SettingsPopup(const QString &title, QWidget *parent);

    QGroupBox *card   (void) const { return m_card; }
    void       addRow (const QString &name, QWidget *field);
    void       showAt (QWidget *anchor);

private:
    QGroupBox   *m_card = nullptr;
    QGridLayout *m_grid = nullptr;
};

#endif // SETTINGSPOPUP_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
