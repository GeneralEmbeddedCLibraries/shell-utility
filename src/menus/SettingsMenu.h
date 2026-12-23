// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      SettingsMenu.h
*@brief     Settings page: how the tool shows things
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup SETTINGSMENU_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef SETTINGSMENU_H
#define SETTINGSMENU_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QByteArray>

class QLabel;
class QLineEdit;
class QPushButton;

////////////////////////////////////////////////////////////////////////////////
// SettingsMenu class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Settings of the tool, kept in AppSettings. Works without a device.
 *  Other pages get the settings from MainWindow (signals), never from here.
 */
class SettingsMenu : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsMenu(QWidget *parent = nullptr);

    // PAR page shows the tree view (default), else the table
    bool parameterTreeView (void) const;

    // Bytes that end every sent and received line (CR LF when never set)
    QByteArray lineTermination (void) const { return m_termination; }

    // Name in the prompt of the CLI console (name of the PC when never set)
    QString promptName (void) const;

signals:
    void lineTerminationChanged (const QByteArray &termination);
    void promptNameChanged      (const QString &name);
    void parameterViewChanged (const bool tree);

private:
    QPushButton * m_treeBtn  = nullptr;
    QPushButton * m_tableBtn = nullptr;

    QLineEdit   * m_terminationEdit = nullptr;
    QLabel      * m_terminationInfo = nullptr;
    QByteArray    m_termination;      // In use

    QLineEdit   * m_promptEdit = nullptr;

    void applyPromptName     (void);
    void applyTermination    (void);
    void showTerminationInUse(void);
};

#endif // SETTINGSMENU_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
