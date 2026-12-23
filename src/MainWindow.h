// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      MainWindow.h
*@brief     Main application window
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup MAINWINDOW_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QMainWindow>
#include <QLabel>
#include <QHash>

#include "menus/PopOutWindow.h"

// Top-level stacked widgets
#include "menus/ComMenu.h"
#include "menus/CliMenu.h"
#include "menus/ParMenu.h"
#include "menus/AboutMenu.h"
#include "menus/SettingsMenu.h"
#include "menus/PlotMenu.h"
#include "menus/ControlMenu.h"

////////////////////////////////////////////////////////////////////////////////
// MainWindow class
////////////////////////////////////////////////////////////////////////////////

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

////////////////////////////////////////////////////////////////////////////////
//  Public Methods/Members
////////////////////////////////////////////////////////////////////////////////
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void showRestored(void);

////////////////////////////////////////////////////////////////////////////////
//  Private Methods/Members
////////////////////////////////////////////////////////////////////////////////
private:
    Ui::MainWindow *ui;

    // Top-level stacked widget objects
    // "::" because GCC 15 refuses a member named like its unqualified class
    ::ComMenu   ComMenu;
    ::CliMenu   CliMenu;
    ::ParMenu   ParMenu;
    ::AboutMenu AboutMenu;
    ::SettingsMenu SettingsMenu;
    ::PlotMenu  PlotMenu;
    ::ControlMenu ControlMenu;

    QLabel *statusBarLeftLabel;
    QLabel *statusBarCentralLabel;
    QLabel *statusBarRigthLabel;

    void setStatusBarColor(const char *color);

    QTimer *centralLableClearTimer;

    // Status bar counters are refreshed at most this often, not per received line
    QTimer *statusUpdateTimer;
    void updateStatusCounters(void);

    // Only the previous and the new active navigation button are restyled
    QPushButton *activeNavBtn = nullptr;
    void centralLableClearTimerCb(void);

    void ComActivity(const QString &data);

    // Pages that can be taken out into their own window (CLI, PAR, PLOT, CTRL)
    struct PopOutPage
    {
        QPushButton  *button      = nullptr;   // Pop-out button on the page
        QString       title;
        PopOutWindow *window      = nullptr;   // Set while the page is out
        QWidget      *placeholder = nullptr;   // Shown in the main window meanwhile
        QByteArray    geometry;                // Last window geometry (AppSettings)
    };
    QHash<QWidget*, PopOutPage> popOutPages;

    void     setupBrandBand(void);
    QLabel  *brandTitle = nullptr;  // Name of the shown page in the brand band
    void     setupPopOut   (QWidget *page, QPushButton *button, const QString &title);
    void     popOutPage    (QWidget *page);
    void     returnPage    (QWidget *page);
    void     showPopOut    (QWidget *page);
    void     closePopOuts  (void);
    QWidget *stackPageFor  (QWidget *page) const;

protected:
    void closeEvent (QCloseEvent *event) override;

////////////////////////////////////////////////////////////////////////////////
//  Slots
////////////////////////////////////////////////////////////////////////////////
public slots:
    void ComPortOpen            (const QString name, const int baudrate);
    void ComPortClosed          (void);
    void ComPortLost            (const QString name);
    void parameterAddedToWatch  (Parameter * par);
};

#endif // MAINWINDOW_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
