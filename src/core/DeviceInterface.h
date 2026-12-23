// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      DeviceInterface.h
*@brief     CLI commands a device must answer, per page of the tool (Device API PDF)
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup DEVICEINTERFACE_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef DEVICEINTERFACE_H
#define DEVICEINTERFACE_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QString>
#include <QStringList>
#include <QVector>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 *  One CLI command the tool sends
 *
 *  Texts may hold `code` spans (Markdown backticks).
 */
struct DeviceInterfaceCommand
{
    QString command;    /**<Command name, e.g. "par_get" */
    QString args;       /**<Arguments after the name, empty if none */
    QString answer;     /**<What the device answers */
    QString use;        /**<What the tool does with it */
    bool    required;   /**<The page does not work without it */
    bool    library;    /**<Comes with the CLI module, else the application registers it */
};

/**
 *  Commands of one page (or part of a page)
 */
struct DeviceInterfaceArea
{
    QString                         title;      /**<Page name */
    QString                         subtitle;   /**<What it is used for */
    QVector<DeviceInterfaceCommand> commands;
    QStringList                     notes;      /**<Formats and rules below the commands */
};

/**
 *  The CLI commands the tool expects from a device's firmware
 *
 *  Kept in one place for the Device API PDF (About page). Change it together with the page parsers.
 */
namespace DeviceInterface
{
    // Rules for every command
    const QStringList &             generalRules    (void);

    // Commands grouped by page
    const QVector<DeviceInterfaceArea> & areas      (void);

    // Whole description as an HTML document for print
    QString                         toHtml          (const QString &appVersion);

    // Description as a PDF file, error text on failure
    QString                         writePdf        (const QString &path, const QString &appVersion);
}

#endif // DEVICEINTERFACE_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
