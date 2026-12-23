// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      AboutMenu.h
*@brief     About information menu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup ABOUTMENU_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef ABOUTMENU_H
#define ABOUTMENU_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>

#include "comm/AppUpdater.h"

class QLabel;
class QPushButton;
class QProgressDialog;

////////////////////////////////////////////////////////////////////////////////
// AboutMenu class
////////////////////////////////////////////////////////////////////////////////

namespace Ui {
class AboutMenu;
}

class AboutMenu : public QWidget
{
    Q_OBJECT

public:
    explicit AboutMenu(QWidget *parent = nullptr);
    ~AboutMenu();

    void checkForUpdates (const bool startup);
    void setPortOpen     (const bool open) { m_portOpen = open; }

signals:
    void updateAvailable (bool available);

private:
    Ui::AboutMenu *ui;

    void loadChangelog (void);

    // Online update
    AppUpdater      *m_updater      = nullptr;
    QLabel          *m_updateStatus = nullptr;
    QPushButton     *m_checkBtn     = nullptr;
    QPushButton     *m_updateBtn    = nullptr;
    QProgressDialog *m_progress     = nullptr;
    bool             m_startupCheck = false;
    bool             m_portOpen     = false;

    void checkFinished   (const QString &error);
    void askToUpdate     (const bool startup);
    void startUpdate     (void);
    void updateFailed    (const QString &error);
    void setUpdateStatus (const QString &text, const char *color);
    void openDeviceApi   (void);
};

#endif // ABOUTMENU_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
