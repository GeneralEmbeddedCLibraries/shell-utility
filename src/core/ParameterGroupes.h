// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ParameterGroupes.h
*@brief     Nested parameter groupes of a par_info reply
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PARAMETERGROUPES_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef PARAMETERGROUPES_H
#define PARAMETERGROUPES_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

#include "core/Parameter.h"

////////////////////////////////////////////////////////////////////////////////
// ParameterGroupe
////////////////////////////////////////////////////////////////////////////////

/**
 *  One groupe node. Node 0 of ParameterGroupes::build() is the invisible
 *  top (level 0); every other node is shown as a groupe bar.
 */
struct ParameterGroupe
{
    QString     key;            // Full path joined by ':' (Parameter::getGroupe)
    QString     name;           // Shown name: last path element
    int         level  = 0;     // 1..3, 0 for the invisible top
    int         parent = -1;    // Node index, -1 for the top
    QList<int>  rows;           // Indices of its own parameters, in reply order
    QList<int>  children;       // Node indices of its subgroupes, in first-appearance order
};

////////////////////////////////////////////////////////////////////////////////
// ParameterGroupes class
////////////////////////////////////////////////////////////////////////////////

/**
 *  par_info groupe lines (":A", ":A:B", ":A:B:C") and the groupe tree of the
 *  parameters. The firmware names the whole chain on each line; a parent
 *  without a line of its own is created, a path that comes again adds its
 *  rows to the node it has. A groupe shows its own rows first, then its
 *  subgroupes (a flat table could not show rows after a subgroupe under
 *  the right bar).
 */
class ParameterGroupes
{
public:
    static constexpr int k_maxLevels = 3;

    static QStringList              parsePath   (const QString &text, bool *ok = nullptr);
    static QVector<ParameterGroupe> build       (const QVector<Parameter> &params);
    static QList<int>               order       (const QVector<ParameterGroupe> &groupes);
    static QStringList              keys        (const QVector<Parameter> &params);
};

#endif // PARAMETERGROUPES_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
