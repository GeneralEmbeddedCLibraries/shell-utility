// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      Cli.cpp
*@brief     CLI command definitions and name resolution
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup CLI
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "Cli.h"

#include <QHash>

////////////////////////////////////////////////////////////////////////////////
// Variables
////////////////////////////////////////////////////////////////////////////////

/**
 *  Forward lookup: command name string → CommandType enum.
 *  Built once at static-initialisation time.
 */
static const QHash<QString, Cli::CommandType> kCommandMap =
{
    { QStringLiteral("help"),          Cli::CommandType::Help },
    { QStringLiteral("intro"),         Cli::CommandType::Intro },
    { QStringLiteral("reset"),         Cli::CommandType::Reset },
    { QStringLiteral("sw_ver"),        Cli::CommandType::SwVer },
    { QStringLiteral("hw_ver"),        Cli::CommandType::HwVer },
    { QStringLiteral("proj_info"),     Cli::CommandType::ProjInfo },
    { QStringLiteral("ch_info"),       Cli::CommandType::ChInfo },
    { QStringLiteral("ch_en"),         Cli::CommandType::ChEnable },
    { QStringLiteral("par_info"),      Cli::CommandType::ParInfo },
    { QStringLiteral("par_set"),       Cli::CommandType::ParSet },
    { QStringLiteral("par_get"),       Cli::CommandType::ParGet },
    { QStringLiteral("par_def"),       Cli::CommandType::ParDef },
    { QStringLiteral("par_def_all"),   Cli::CommandType::ParDefAll },
    { QStringLiteral("par_save"),      Cli::CommandType::ParSave },
    { QStringLiteral("watch_start"),   Cli::CommandType::WatchStart },
    { QStringLiteral("watch_stop"),    Cli::CommandType::WatchStop },
    { QStringLiteral("watch_channel"), Cli::CommandType::WatchChannel },
    { QStringLiteral("watch_rate"),    Cli::CommandType::WatchRate },
    { QStringLiteral("watch_info"),    Cli::CommandType::WatchInfo },
    { QStringLiteral("watch_save"),    Cli::CommandType::WatchSave },
};

/**
 *  Reverse lookup: CommandType enum → command name string.
 *  Derived from kCommandMap at static-initialisation time.
 */
static const QHash<Cli::CommandType, QString> kCommandNameMap = []
{
    QHash<Cli::CommandType, QString> rev;
    for (auto it = kCommandMap.constBegin(); it != kCommandMap.constEnd(); ++it)
        rev.insert(it.value(), it.key());
    return rev;
}();

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Cli Constructor
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
Cli::Cli()
{
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get the canonical command name string for a given CommandType
*
* @param[in]    cmd - Command type enum value
* @return       Command name string, "unknown" if the type is not in the map
*/
////////////////////////////////////////////////////////////////////////////////
QString Cli::getCommandName(const CommandType cmd)
{
    const auto it = kCommandNameMap.constFind(cmd);
    return (it != kCommandNameMap.constEnd()) ? it.value() : QStringLiteral("unknown");
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get the names of all supported commands
*
* @return   Names, in no order
*/
////////////////////////////////////////////////////////////////////////////////
QStringList Cli::commandNames(void)
{
    return kCommandMap.keys();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
