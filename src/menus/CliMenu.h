// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      CliMenu.h
*@brief     Command Line Interface (CLI) Menu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup CLIMENU_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef CLIMENU_H
#define CLIMENU_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QElapsedTimer>
#include <QWidget>
#include <QObject>
#include <QEvent>
#include <QPushButton>

#include "menus/CliConsole.h"

class QSpacerItem;
class RemovableRow;

////////////////////////////////////////////////////////////////////////////////
// CliMenu class
////////////////////////////////////////////////////////////////////////////////

namespace Ui {
class CliMenu;
}

class CliMenu : public QWidget
{
    Q_OBJECT

////////////////////////////////////////////////////////////////////////////////
//  Public Methods/Members
////////////////////////////////////////////////////////////////////////////////
public:
    explicit CliMenu(QWidget *parent = nullptr);
    ~CliMenu();

    QPushButton *popOutButton (void) const { return m_popOutBtn; }

////////////////////////////////////////////////////////////////////////////////
//  Protected Methods/Members
////////////////////////////////////////////////////////////////////////////////
protected:
    bool eventFilter (QObject *obj, QEvent *event) override;

////////////////////////////////////////////////////////////////////////////////
//  Private Methods/Members
////////////////////////////////////////////////////////////////////////////////
private slots:
    void on_clearBtn_clicked();
    void on_exportBtn_clicked();
    void on_helpBtn_clicked();
    void on_resetBtn_clicked();
    void on_addCustomBtn_clicked();
    void on_msgTimestampCBox_stateChanged   (int arg1);
    void on_freezeConsoleCBox_stateChanged  (int arg1);
    void on_showRawMsgCBox_stateChanged     (int arg1);
    void on_verboseOutputCBox_stateChanged  (int arg1);

private:
    Ui::CliMenu *ui;

    // Takes the page into its own window (handled by MainWindow)
    QPushButton *m_popOutBtn = nullptr;

    // Folder of the last console export, empty: current folder
    QString m_exportDir;

    // Custom command rows, in order, for this session only
    QList<RemovableRow*> customRows;

    void printToConsole  (QList<CliConsole::Part> parts, const bool force = false);
    void printPromptLine (const QString &text);
    void sendCommand     (const QString &cmd);
    void sendQuickCommand (const QString &cmd);

    // Commands of the device for Tab, taken from its answer to "help"
    QStringList   m_deviceCommands;
    bool          m_helpPending = false;    // Lines may belong to the answer
    QElapsedTimer m_helpTimer;              // Since "help" or its last command

    void learnCommand     (const QString &line);

    bool askCustomCommand    (const QString &title, QString &cmd);
    void addCustomButton     (const QString &cmd);
    void setCustomButtonCmd  (QPushButton *btn, const QString &cmd);
    void showCustomMenu      (QPushButton *btn, const QPoint &pos);
    void removeCustomButton  (QPushButton *btn);
    void saveCustomCommands  (void);

    // Above System commands, stretches while the options are next to the console
    QSpacerItem *m_systemSpacer = nullptr;
    void updateOptionsSpacer (void);

    void printNormal    (const QString &text);
    void printError     (const QString &text);
    void printWarning   (const QString &text);

////////////////////////////////////////////////////////////////////////////////
//  Signals
////////////////////////////////////////////////////////////////////////////////
signals:
    void transmitCommand(const QString &cmd);
    void consoleCleared (void);                     // With Ctrl+L

////////////////////////////////////////////////////////////////////////////////
//  Slots
////////////////////////////////////////////////////////////////////////////////
public slots:
    void enableAllWidgets   (void);
    void disableAllWidgets  (void);
    void newLineReceived    (const QString &line);
    void focusOnCommandLine (void);
    void printCommand       (const QString &text);
    void setPromptName      (const QString &name);

    // Commands of other pages and their responses: shown only when verbose
    void backgroundLineReceived (const QString &line);
    void printBackgroundCommand (const QString &text);
};

#endif // CLIMENU_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
