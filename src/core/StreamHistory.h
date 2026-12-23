// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      StreamHistory.h
*@brief     Index of a PLOT recording (CSV), the visible part read on demand
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup STREAMHISTORY_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef STREAMHISTORY_H
#define STREAMHISTORY_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 *  '#' lines and the column header row of a recording
 */
struct StreamCsvHeader
{
    int         periodMs = 0;       // "# Sample period: N ms", 0 if missing
    QStringList plots;              // "# Plots: 1,2,-", plot of each channel
    QStringList columns;            // Header cells after the time column
};

////////////////////////////////////////////////////////////////////////////////
// StreamHistory class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Only an index stays in memory: per block of BLOCK_ROWS rows its position
 *  in the file, its time span and the minimum and maximum of every channel.
 *  points() draws a long time span from these (min/max per pixel, the
 *  "decimation"), a short one from the raw rows, read from the file then
 *  (with a margin, so dragging does not read on every step).
 *
 *  Built by load() for an import, or row by row with append() while
 *  StreamRecorder writes the file. Times in the file are seconds from the
 *  recording start; view time (plot X) = file time + time offset.
 */
class StreamHistory
{
public:
    // Return false to cancel
    using Progress = std::function<bool(qint64 done, qint64 total)>;

    static constexpr int    BLOCK_ROWS   = 64;
    static constexpr qint64 RAW_MAX_ROWS = 30000;     // Up to this many rows in view: raw samples

    void clear      (void);
    bool load       (const QString &path, const Progress &progress);
    void beginLive  (const QString &path, const int channels, const double timeOffset,
                     const std::function<void()> &beforeRead);
    void append     (const qint64 rowOffset, const qint64 endOffset, const double fileTimeS,
                     const QVector<double> &values);

    QVector<QVector<QPointF>> points (const double t0, const double t1, const int buckets);

    bool                    isEmpty     (void) const { return m_rows == 0; }
    int                     channels    (void) const { return m_channels; }
    qint64                  rows        (void) const { return m_rows; }
    double                  startTime   (void) const;
    double                  endTime     (void) const;
    const StreamCsvHeader  &header      (void) const { return m_header; }
    const QVector<double>  &lastValues  (void) const { return m_last; }
    QString                 errorString (void) const { return m_error; }

private:
    struct Block
    {
        qint64 offset;              // File position of the first row
        double t0;                  // File time of the first and last row
        double t1;
        int    rows;
        bool   gap;                 // Has a gap row (all values empty)
    };

    bool readRows (int b0, int b1);

    QString               m_path;
    int                   m_channels   = 0;
    double                m_timeOffset = 0.0;
    std::function<void()> m_beforeRead;             // Recording: flush before reading the file
    StreamCsvHeader       m_header;
    QString               m_error;

    QVector<Block>        m_blocks;
    QVector<float>        m_min;                    // [block * channels + channel]
    QVector<float>        m_max;
    qint64                m_rows       = 0;
    qint64                m_end        = 0;         // File position after the last row
    QVector<double>       m_last;                   // Values of the last row that is not a gap

    // Raw rows of blocks m_cacheB0..m_cacheB1
    int                      m_cacheB0       = -1;
    int                      m_cacheB1       = -1;
    int                      m_cacheLastRows = 0;   // Rows of block m_cacheB1 when read (it may still grow)
    QVector<double>          m_cacheT;
    QVector<QVector<double>> m_cacheV;
};

#endif // STREAMHISTORY_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
