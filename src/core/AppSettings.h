// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      AppSettings.h
*@brief     User settings of the tool, kept over restarts
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup APPSETTINGS_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef APPSETTINGS_H
#define APPSETTINGS_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QString>
#include <QVariant>

class QAbstractButton;

////////////////////////////////////////////////////////////////////////////////
// Keys
////////////////////////////////////////////////////////////////////////////////

// Only how the user set up the tool: window, layout, page options. Nothing
// read from a device (parameters, values, watch channels, CTRL cards, rate).
namespace AppSettingsKey
{
    // Settings page
    constexpr const char *ParameterView     = "settings/parameterView";    // "tree" / "table"
    constexpr const char *LineTermination   = "settings/lineTermination";  // As typed, e.g. \r\n

    // Main window and pop-out windows
    constexpr const char *WindowGeometry    = "window/geometry";           // Normal (not maximized) rect
    constexpr const char *WindowMaximized   = "window/maximized";
    constexpr const char *WindowPopOut      = "window/popOut/";            // + page name: geometry

    // PAR
    constexpr const char *ParTreeSplit      = "par/treeSplit";             // Splitter state
    constexpr const char *ParTreeColumns    = "par/treeColumns";           // Value, unit widths
    constexpr const char *ParTableColumns   = "par/tableWidths";           // ID, name, value, unit widths
    constexpr const char *ParOnlyChanged    = "par/showOnlyChanged";
    constexpr const char *ParHideGroups     = "par/hideGroups";

    // COM (not the port: it follows the connected device)
    constexpr const char *ComBaudrate       = "com/baudrate";
    constexpr const char *ComAutoConnect    = "com/autoConnect";

    // CLI
    constexpr const char *CliTimestamps     = "cli/timestamps";
    constexpr const char *CliRawTraffic     = "cli/rawTraffic";
    constexpr const char *CliVerbose        = "cli/verbose";
    constexpr const char *CliCustomCommands = "cli/customCommands";
    constexpr const char *CliHistory        = "cli/history";               // Typed commands, oldest first
    constexpr const char *CliPromptName     = "cli/promptName";            // Not set: name of the PC

    // PLOT (not the rate: it is set in the device)
    constexpr const char *PlotWindowS       = "plot/windowS";
    constexpr const char *PlotAutoYScale    = "plot/autoYScale";
    constexpr const char *PlotYMin          = "plot/yMin";
    constexpr const char *PlotYMax          = "plot/yMax";
}

////////////////////////////////////////////////////////////////////////////////
// AppSettings class
////////////////////////////////////////////////////////////////////////////////

/**
 *  The one place that reads and writes the user settings (QSettings
 *  "ShellUtility"/"ShellUtility", the registry on Windows). Keys are in
 *  AppSettingsKey; the default of a key is given by the caller, usually
 *  the widget's own state from its .ui file.
 *
 *  Options are saved when the user changes them, layout (window, column
 *  widths) when the app closes. After resetUser() the layout is not saved
 *  again before the app closes, so the next start uses the defaults.
 */
class AppSettings
{
public:
    static QVariant value       (const QString &key, const QVariant &fallback = QVariant());
    static void     setValue    (const QString &key, const QVariant &value);

    // Load a switch or check box and save it when the user clicks it
    // (changes made by code, e.g. auto-reconnect turned off on disconnect,
    // are not saved)
    static void     bindSwitch  (QAbstractButton *button, const QString &key);

    static void     resetUser   (void);
    static bool     isReset     (void);
};

#endif // APPSETTINGS_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
