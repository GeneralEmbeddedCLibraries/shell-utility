// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      Cli.h
*@brief     CLI command definitions and name resolution
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup CLI_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef CLI_H
#define CLI_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QString>
#include <QStringList>

////////////////////////////////////////////////////////////////////////////////
// Cli class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Provides the canonical command-name strings for every CLI command supported
 *  by the device and a bidirectional lookup between the enum and the string.
 */
class Cli
{
public:
    Cli();

    /**< List of all supported commands exchanged with the device */
    enum class CommandType
    {
        Help = 0,
        Intro,
        Reset,
        SwVer,
        HwVer,
        ProjInfo,
        ChInfo,
        ChEnable,
        ParInfo,
        ParSet,
        ParGet,
        ParDef,
        ParDefAll,
        ParSave,
        WatchStart,
        WatchStop,
        WatchChannel,
        WatchRate,
        WatchInfo,
        WatchSave,

        // TODO: Implement for osci as well...

        NumOf,
        Unknown,
    };

    struct Command
    {
        CommandType type;
        QString     args;
    };

    QString getCommandName(const CommandType cmd);

    // Names of all commands above
    static QStringList commandNames(void);
};

#endif // CLI_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
