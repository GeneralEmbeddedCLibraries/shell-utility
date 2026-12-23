// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      StreamHistory.cpp
*@brief     Index of a PLOT recording (CSV), the visible part read on demand
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup STREAMHISTORY
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "StreamHistory.h"

#include <QFile>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// File is read in pieces of this size while it is indexed
#define STREAMHISTORY_CHUNK_SIZE    ( 8 * 1024 * 1024 )

static const double k_nan = std::numeric_limits<double>::quiet_NaN();

////////////////////////////////////////////////////////////////////////////////
// Static helpers
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parse a number field
*
* @param[in]    p       - Field start
* @param[in]    end     - Field end
* @return       Value, NaN for an empty or invalid field
*/
////////////////////////////////////////////////////////////////////////////////
static double StreamHistory_Number(const char *p, const char *end)
{
    while (( p < end ) && ( *p == ' ' )) p++;
    if ( p == end ) return k_nan;

    double value = 0.0;
    const std::from_chars_result r = std::from_chars( p, end, value );
    return ( r.ec == std::errc()) ? value : k_nan;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Parse a data row "time,value,value,..."
*
* @param[in]    p           - Row start
* @param[in]    end         - Row end (without the line end)
* @param[in]    channels    - Number of value columns
* @param[out]   time        - Time, s
* @param[out]   values      - Values (NaN for empty or missing cells), channels long
* @return       True if the row has a time
*/
////////////////////////////////////////////////////////////////////////////////
static bool StreamHistory_ParseRow(const char *p, const char *end, const int channels, double &time, double *values)
{
    while (( end > p ) && (( end[-1] == '\r' ) || ( end[-1] == ' ' ))) end--;
    if ( p == end ) return false;

    const char *field = p;
    const char *comma = static_cast<const char*>( std::memchr( field, ',', end - field ));
    const char *fieldEnd = comma ? comma : end;

    time = StreamHistory_Number( field, fieldEnd );
    if ( std::isnan( time )) return false;

    for ( int c = 0; c < channels; c++ )
    {
        if ( fieldEnd == end )
        {
            values[c] = k_nan;
            continue;
        }
        field    = fieldEnd + 1;
        comma    = static_cast<const char*>( std::memchr( field, ',', end - field ));
        fieldEnd = comma ? comma : end;
        values[c] = StreamHistory_Number( field, fieldEnd );
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Split a CSV header row; quoted cells may hold commas
*
* @param[in]    line    - Row
* @return       Cells, trimmed
*/
////////////////////////////////////////////////////////////////////////////////
static QStringList StreamHistory_SplitHeader(const QString &line)
{
    QStringList fields;
    QString     field;
    bool        quoted = false;

    for ( const QChar c : line )
    {
        if ( c == '"' )                  quoted = !quoted;
        else if (( c == ',' ) && !quoted ) { fields.append( field.trimmed()); field.clear(); }
        else                             field += c;
    }
    fields.append( field.trimmed());
    return fields;
}

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Forget the recording
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void StreamHistory::clear()
{
    *this = StreamHistory();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Index a recording file (import)
*
*           Reads the whole file once. View time starts at 0 with the first
*           row (old exports start later).
*
* @param[in]    path        - CSV file
* @param[in]    progress    - Called after every read piece
* @return       True on success; else errorString() tells why (empty: cancelled)
*/
////////////////////////////////////////////////////////////////////////////////
bool StreamHistory::load(const QString &path, const Progress &progress)
{
    clear();
    m_path = path;

    QFile file( path );
    if ( !file.open( QIODevice::ReadOnly ))
    {
        m_error = file.errorString();
        return false;
    }
    const qint64 total = file.size();

    // '#' lines, then the column header row
    qint64 pos        = 0;
    bool   headerRead = false;
    while ( !headerRead && !file.atEnd())
    {
        const QByteArray raw  = file.readLine();
        pos += raw.size();

        const QString line = QString::fromUtf8( raw ).trimmed();
        if ( line.isEmpty()) continue;

        if ( line.startsWith( '#' ))
        {
            if ( line.startsWith( "# Sample period:" ))
                m_header.periodMs = line.section( ':', 1 ).remove( "ms" ).trimmed().toInt();
            else if ( line.startsWith( "# Plots:" ))
                m_header.plots = line.section( ':', 1 ).trimmed().split( ',' );
            continue;
        }

        m_header.columns = StreamHistory_SplitHeader( line ).mid( 1 );
        headerRead = true;
    }

    if ( m_header.columns.isEmpty())
    {
        m_error = "File has no channel columns.";
        return false;
    }
    m_channels = static_cast<int>( m_header.columns.size());

    // Data rows, in pieces; a row cut at the end of a piece waits for the next
    QVector<double> values( m_channels );
    QByteArray      buf;
    qint64          bufStart = pos;      // File position of buf[0]
    bool            first    = true;
    double          lastT    = -std::numeric_limits<double>::infinity();

    while ( true )
    {
        const QByteArray more  = file.read( STREAMHISTORY_CHUNK_SIZE );
        const bool       atEnd = more.isEmpty();
        buf += more;

        const char  *d = buf.constData();
        const qint64 n = buf.size();
        qint64       i = 0;

        while ( i < n )
        {
            const char *nl = static_cast<const char*>( std::memchr( d + i, '\n', n - i ));
            if ( !nl && !atEnd ) break;

            const qint64 lineEnd = nl ? ( nl - d ) : n;
            double       t       = 0.0;

            if ( StreamHistory_ParseRow( d + i, d + lineEnd, m_channels, t, values.data()) && ( t >= lastT ))
            {
                if ( first )
                {
                    m_timeOffset = -t;
                    first        = false;
                }
                lastT = t;
                append( bufStart + i, std::min( bufStart + lineEnd + 1, total ), t, values );
            }
            i = lineEnd + 1;
        }

        const qint64 used = std::min( i, n );
        buf.remove( 0, used );
        bufStart += used;

        if ( atEnd ) break;

        if ( progress && !progress( bufStart, total ))
        {
            clear();
            return false;
        }
    }

    if ( m_rows == 0 )
    {
        m_error = "File has no samples.";
        return false;
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Start an index for a recording that is being written
*
* @param[in]    path        - CSV file StreamRecorder writes
* @param[in]    channels    - Number of value columns
* @param[in]    timeOffset  - View time of the recording start
* @param[in]    beforeRead  - Called before rows are read from the file
*                             (writes the rows StreamRecorder still buffers)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void StreamHistory::beginLive(const QString &path, const int channels, const double timeOffset,
                              const std::function<void()> &beforeRead)
{
    clear();
    m_path       = path;
    m_channels   = channels;
    m_timeOffset = timeOffset;
    m_beforeRead = beforeRead;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Add a row to the index
*
* @param[in]    rowOffset   - File position of the row
* @param[in]    endOffset   - File position after the row
* @param[in]    fileTimeS   - Time of the row (file time), s
* @param[in]    values      - Values, NaN for empty cells (all NaN: a gap)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void StreamHistory::append(const qint64 rowOffset, const qint64 endOffset, const double fileTimeS,
                           const QVector<double> &values)
{
    if ( m_blocks.isEmpty() || ( m_blocks.last().rows >= BLOCK_ROWS ))
    {
        m_blocks.append( Block{ rowOffset, fileTimeS, fileTimeS, 0, false });
        m_min.resize( m_min.size() + m_channels,  std::numeric_limits<float>::infinity());
        m_max.resize( m_max.size() + m_channels, -std::numeric_limits<float>::infinity());
    }

    Block       &block = m_blocks.last();
    const qint64 base  = static_cast<qint64>( m_blocks.size() - 1 ) * m_channels;
    bool         gap   = true;

    for ( int c = 0; c < m_channels && c < values.size(); c++ )
    {
        const double v = values[c];
        if ( std::isnan( v )) continue;

        gap = false;
        m_min[base + c] = std::min( m_min[base + c], static_cast<float>( v ));
        m_max[base + c] = std::max( m_max[base + c], static_cast<float>( v ));
    }

    block.t1   = fileTimeS;
    block.rows++;
    block.gap |= gap;

    if ( !gap ) m_last = values;
    m_rows++;
    m_end = endOffset;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    View time of the first row
*
* @return   Time, s (0 without rows)
*/
////////////////////////////////////////////////////////////////////////////////
double StreamHistory::startTime() const
{
    return m_blocks.isEmpty() ? 0.0 : m_blocks.first().t0 + m_timeOffset;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    View time of the last row
*
* @return   Time, s (0 without rows)
*/
////////////////////////////////////////////////////////////////////////////////
double StreamHistory::endTime() const
{
    return m_blocks.isEmpty() ? 0.0 : m_blocks.last().t1 + m_timeOffset;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Points of every channel to draw a time span
*
*           Up to RAW_MAX_ROWS rows in the span: the raw samples (NaN for no
*           value). More: per pixel column (bucket) the minimum and maximum of
*           the blocks in it, so spikes stay visible; a NaN point after a
*           bucket with a gap breaks the line there. One block more on each
*           side lets the lines run on to the plot edges.
*
* @param[in]    t0      - Span start, view time, s
* @param[in]    t1      - Span end, view time, s
* @param[in]    buckets - Plot width, px
* @return       Points (view time, value) per channel
*/
////////////////////////////////////////////////////////////////////////////////
QVector<QVector<QPointF>> StreamHistory::points(const double t0, const double t1, const int buckets)
{
    QVector<QVector<QPointF>> out( m_channels );
    if ( m_blocks.isEmpty() || !( t1 > t0 )) return out;

    const double f0 = t0 - m_timeOffset;
    const double f1 = t1 - m_timeOffset;
    const int    n  = static_cast<int>( m_blocks.size());

    // First block ending at or after f0, last block starting at or before f1
    int b0 = static_cast<int>( std::lower_bound( m_blocks.cbegin(), m_blocks.cend(), f0,
                                                 []( const Block &b, double t ) { return b.t1 < t; }) - m_blocks.cbegin());
    int b1 = static_cast<int>( std::upper_bound( m_blocks.cbegin(), m_blocks.cend(), f1,
                                                 []( double t, const Block &b ) { return t < b.t0; }) - m_blocks.cbegin()) - 1;
    b0 = std::max( 0, b0 - 1 );
    b1 = std::min( n - 1, b1 + 1 );
    if ( b1 < b0 ) return out;

    const qint64 rows = static_cast<qint64>( b1 - b0 + 1 ) * BLOCK_ROWS;

    if ( rows <= RAW_MAX_ROWS )
    {
        if ( !readRows( b0, b1 )) return out;

        const auto lo = std::lower_bound( m_cacheT.cbegin(), m_cacheT.cend(), m_blocks[b0].t0 ) - m_cacheT.cbegin();
        const auto hi = std::upper_bound( m_cacheT.cbegin(), m_cacheT.cend(), m_blocks[b1].t1 ) - m_cacheT.cbegin();

        for ( int c = 0; c < m_channels; c++ )
        {
            out[c].reserve( hi - lo );
            for ( auto j = lo; j < hi; j++ )
                out[c].append( QPointF( m_cacheT[j] + m_timeOffset, m_cacheV[c][j] ));
        }
        return out;
    }

    // Min/max per bucket; index 0 and buckets + 1 hold the blocks outside the span
    const int    nb = std::max( 1, buckets ) + 2;
    const double w  = ( f1 - f0 ) / ( nb - 2 );

    QVector<float> bmin( nb * m_channels,  std::numeric_limits<float>::infinity());
    QVector<float> bmax( nb * m_channels, -std::numeric_limits<float>::infinity());
    QVector<char>  bused( nb, 0 );
    QVector<char>  bgap ( nb, 0 );

    for ( int b = b0; b <= b1; b++ )
    {
        const Block &block = m_blocks[b];
        const double mid   = ( block.t0 + block.t1 ) / 2.0;
        const int    k     = std::clamp( static_cast<int>( std::floor(( mid - f0 ) / w )) + 1, 0, nb - 1 );

        bused[k]  = 1;
        bgap[k]  |= block.gap;

        const qint64 src = static_cast<qint64>( b ) * m_channels;
        const qint64 dst = static_cast<qint64>( k ) * m_channels;
        for ( int c = 0; c < m_channels; c++ )
        {
            bmin[dst + c] = std::min( bmin[dst + c], m_min[src + c] );
            bmax[dst + c] = std::max( bmax[dst + c], m_max[src + c] );
        }
    }

    for ( int c = 0; c < m_channels; c++ )
        out[c].reserve( nb * 2 );

    for ( int k = 0; k < nb; k++ )
    {
        if ( !bused[k] ) continue;

        const double t = f0 + ( k - 0.5 ) * w + m_timeOffset;
        for ( int c = 0; c < m_channels; c++ )
        {
            const float lo = bmin[k * m_channels + c];
            const float hi = bmax[k * m_channels + c];
            if ( lo <= hi )
            {
                out[c].append( QPointF( t, lo ));
                if ( hi > lo ) out[c].append( QPointF( t, hi ));
            }
            if ( bgap[k] ) out[c].append( QPointF( t, k_nan ));
        }
    }
    return out;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Read the raw rows of blocks b0..b1 into the cache
*
*           Kept when the cache already holds them (unless its last block has
*           grown since); otherwise reads them with as many blocks again on
*           each side.
*
* @param[in]    b0  - First block
* @param[in]    b1  - Last block
* @return       True if the cache holds the rows
*/
////////////////////////////////////////////////////////////////////////////////
bool StreamHistory::readRows(int b0, int b1)
{
    if (( m_cacheB0 >= 0 ) && ( b0 >= m_cacheB0 ) && ( b1 <= m_cacheB1 )
        && (( b1 < m_cacheB1 ) || ( m_blocks[m_cacheB1].rows == m_cacheLastRows )))
    {
        return true;
    }

    const int n    = static_cast<int>( m_blocks.size());
    const int span = b1 - b0 + 1;
    b0 = std::max( 0,     b0 - span );
    b1 = std::min( n - 1, b1 + span );

    if ( m_beforeRead ) m_beforeRead();

    QFile file( m_path );
    if ( !file.open( QIODevice::ReadOnly ) || !file.seek( m_blocks[b0].offset ))
        return false;

    const qint64     endOffset = ( b1 + 1 < n ) ? m_blocks[b1 + 1].offset : m_end;
    const QByteArray data      = file.read( endOffset - m_blocks[b0].offset );

    m_cacheT.clear();
    m_cacheV = QVector<QVector<double>>( m_channels );
    const qint64 expected = static_cast<qint64>( b1 - b0 + 1 ) * BLOCK_ROWS;
    m_cacheT.reserve( expected );
    for ( QVector<double> &v : m_cacheV ) v.reserve( expected );

    QVector<double> values( m_channels );
    const char     *d   = data.constData();
    const char     *end = d + data.size();

    while ( d < end )
    {
        const char *nl      = static_cast<const char*>( std::memchr( d, '\n', end - d ));
        const char *lineEnd = nl ? nl : end;
        double      t       = 0.0;

        if ( StreamHistory_ParseRow( d, lineEnd, m_channels, t, values.data()))
        {
            m_cacheT.append( t );
            for ( int c = 0; c < m_channels; c++ ) m_cacheV[c].append( values[c] );
        }
        d = lineEnd + 1;
    }

    m_cacheB0       = b0;
    m_cacheB1       = b1;
    m_cacheLastRows = m_blocks[b1].rows;
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
