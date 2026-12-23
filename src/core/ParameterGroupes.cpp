// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ParameterGroupes.cpp
*@brief     Nested parameter groupes of a par_info reply
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PARAMETERGROUPES_API
* @{ <!-- BEGIN GROUP -->
*
*   Following functions are part of the parameter groupes API.
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "ParameterGroupes.h"

#include <QHash>
#include <QDebug>

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Groupe path of a par_info groupe line
*
*           The text after the first ':' holds the levels separated by ':',
*           each trimmed. Empty (": " after the header) is the root groupe.
*           More than k_maxLevels levels or an empty level is malformed: the
*           whole trimmed text becomes one flat groupe and a warning is
*           logged, so no parameter is lost.
*
* @param[in]    text    - Line without its first ':'
* @param[out]   ok      - false for a malformed line (optional)
* @return   Groupe names from the top level down, empty for the root
*/
////////////////////////////////////////////////////////////////////////////////
QStringList ParameterGroupes::parsePath(const QString &text, bool *ok)
{
    if ( nullptr != ok ) *ok = true;

    const QString trimmed = text.trimmed();
    if ( trimmed.isEmpty()) return QStringList();

    QStringList path = trimmed.split( QLatin1Char( ':' ));
    bool        valid = ( path.size() <= k_maxLevels );

    for ( QString &name : path )
    {
        name = name.trimmed();
        valid = valid && !name.isEmpty();
    }

    if ( valid ) return path;

    qWarning( "par_info: malformed groupe line \":%s\", shown as one groupe", qPrintable( text ));
    if ( nullptr != ok ) *ok = false;
    return QStringList{ trimmed };
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Groupe tree of the parameters
*
*           Nodes and rows keep the order they first appear in. A parent
*           without parameters of its own is created on the way to its
*           subgroupe; a path that comes again gets its rows added.
*
* @param[in]    params  - Parameters in reply order
* @return   Nodes, [0] is the invisible top (level 0)
*/
////////////////////////////////////////////////////////////////////////////////
QVector<ParameterGroupe> ParameterGroupes::build(const QVector<Parameter> &params)
{
    QVector<ParameterGroupe> groupes( 1 );
    QHash<QString, int>      byKey;

    for ( int i = 0; i < params.size(); i++ )
    {
        const QStringList path = params[i].getGroupePath();

        // Root groupe (rows before the first named groupe): one bar without a name
        const int depth = qMax( 1, path.size());
        int       node  = 0;

        for ( int d = 1; d <= depth; d++ )
        {
            const QStringList sub = path.mid( 0, d );
            const QString     key = sub.join( QLatin1Char( ':' ));
            auto              it  = byKey.constFind( key );

            if ( byKey.constEnd() != it )
            {
                node = it.value();
                continue;
            }

            ParameterGroupe g;
            g.key    = key;
            g.name   = sub.isEmpty() ? QString() : sub.last();
            g.level  = d;
            g.parent = node;
            groupes.append( g );

            const int index = groupes.size() - 1;
            groupes[node].children.append( index );
            byKey.insert( key, index );
            node = index;
        }

        groupes[node].rows.append( i );
    }

    return groupes;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Nodes in display order (depth first), without the top
*
* @param[in]    groupes - Result of build()
* @return   Node indices
*/
////////////////////////////////////////////////////////////////////////////////
QList<int> ParameterGroupes::order(const QVector<ParameterGroupe> &groupes)
{
    QList<int> result;
    QList<int> stack;

    if ( groupes.isEmpty()) return result;

    for ( int c = groupes[0].children.size() - 1; c >= 0; c-- ) stack.append( groupes[0].children[c] );

    while ( !stack.isEmpty())
    {
        const int node = stack.takeLast();
        result.append( node );

        for ( int c = groupes[node].children.size() - 1; c >= 0; c-- ) stack.append( groupes[node].children[c] );
    }

    return result;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Keys of every groupe, also of parents without own parameters
*
* @param[in]    params  - Parameters
* @return   Groupe keys
*/
////////////////////////////////////////////////////////////////////////////////
QStringList ParameterGroupes::keys(const QVector<Parameter> &params)
{
    QStringList result;
    const QVector<ParameterGroupe> groupes = build( params );

    for ( int i = 1; i < groupes.size(); i++ ) result.append( groupes[i].key );

    return result;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
