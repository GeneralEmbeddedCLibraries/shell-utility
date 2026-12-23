// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      StreamRecorder.h
*@brief     Write the PLOT stream samples to a CSV file while they arrive
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup STREAMRECORDER_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef STREAMRECORDER_H
#define STREAMRECORDER_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QStringList>

////////////////////////////////////////////////////////////////////////////////
// StreamRecorder class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Rows are "time,value,value,...", the format StreamHistory reads. Time is
 *  in seconds from the start of the recording; the caller (PlotMenu) gives it,
 *  a gap (stream stopped) is a row with all values empty.
 *
 *  Rows are buffered by QFile; flush() writes them (PlotMenu every second).
 */
class StreamRecorder
{
public:
    ~StreamRecorder() { stop(); }

    bool   start      (const QString &path, const QByteArray &header);
    void   stop       (void);
    bool   flush      (void);
    qint64 appendRow  (const double timeS, const QStringList &values);
    qint64 appendGap  (const double timeS, const int columns);

    bool    isActive    (void) const { return m_file.isOpen(); }
    qint64  pos         (void) const { return m_file.pos(); }
    qint64  elapsedMs   (void) const { return m_clock.isValid() ? m_clock.elapsed() : 0; }
    QString path        (void) const { return m_file.fileName(); }
    QString errorString (void) const { return m_error; }

private:
    qint64 write (const QByteArray &row);

    QFile         m_file;
    QString       m_error;                  // Last write error
    QElapsedTimer m_clock;                  // Since the recording start
};

#endif // STREAMRECORDER_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
