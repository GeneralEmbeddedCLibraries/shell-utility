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
#include <QWidget>
#include <QObject>
#include <QEvent>
#include <QKeyEvent>
#include <QDebug>
#include <QQueue>
#include <QPushButton>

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

    QQueue<QString> *cmdFifo;
    int              cmdIdx = 0;

    // Custom command rows, in order, for this session only
    QList<RemovableRow*> customRows;

    void printToConsole (const QString &text, const QColor &color, const QFont &font, const bool force = false);
    void commandSend    (void);
    void sendQuickCommand (const QString &cmd);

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

    void onCmdLineUpKeyPressed   (void);
    void onCmdLineDownKeyPressed (void);

////////////////////////////////////////////////////////////////////////////////
//  Signals
////////////////////////////////////////////////////////////////////////////////
signals:
    void transmitCommand(const QString &cmd);

////////////////////////////////////////////////////////////////////////////////
//  Slots
////////////////////////////////////////////////////////////////////////////////
public slots:
    void enableAllWidgets   (void);
    void disableAllWidgets  (void);
    void newLineReceived    (const QString &line);
    void focusOnCommandLine (void);
    void printCommand       (const QString &text);

    // Commands of other pages and their responses: shown only when verbose
    void backgroundLineReceived (const QString &line);
    void printBackgroundCommand (const QString &text);
};

////////////////////////////////////////////////////////////////////////////////
// KeyPressFilter class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Event filter installed on the CLI command line edit to intercept Up/Down
 *  arrow key presses for command-history navigation.  All other events are
 *  passed through unmodified.
 */
class KeyPressFilter : public QObject
{
    Q_OBJECT

public:
    explicit KeyPressFilter(QObject *parent = nullptr) : QObject(parent) {}

signals:
    void upKeyPressed();
    void downKeyPressed();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress)
        {
            QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);

            if (keyEvent->key() == Qt::Key_Up)
            {
                emit upKeyPressed();
                return true; // Event handled, stop further processing
            }
            else if (keyEvent->key() == Qt::Key_Down)
            {
                emit downKeyPressed();
                return true; // Event handled, stop further processing
            }
        }

        // Pass the event on to the parent class
        return QObject::eventFilter(obj, event);
    }
};

#endif // CLIMENU_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
