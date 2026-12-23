// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      StreamRecorder.cpp
*@brief     Write the PLOT stream samples to a CSV file while they arrive
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup STREAMRECORDER
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "StreamRecorder.h"

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Create the file and write the header
*
* @param[in]    path    - CSV file, replaced if it exists
* @param[in]    header  - Comment lines and the column header row
* @return       True if the file is open; else errorString() tells why
*/
////////////////////////////////////////////////////////////////////////////////
bool StreamRecorder::start(const QString &path, const QByteArray &header)
{
    stop();

    m_error.clear();
    m_file.setFileName( path );
    if ( !m_file.open( QIODevice::WriteOnly | QIODevice::Truncate ))
    {
        m_error = m_file.errorString();
        return false;
    }

    if (( m_file.write( header ) != header.size()) || !m_file.flush())
    {
        m_error = m_file.errorString();
        m_file.close();
        return false;
    }

    m_clock.start();
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Write the buffered rows and close the file
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void StreamRecorder::stop()
{
    if ( !m_file.isOpen()) return;

    m_file.close();
    m_clock.invalidate();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Write the buffered rows to the disk
*
* @return   True on success; else errorString() tells why
*/
////////////////////////////////////////////////////////////////////////////////
bool StreamRecorder::flush()
{
    if ( !m_file.isOpen() || m_file.flush()) return true;

    m_error = m_file.errorString();
    return false;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Append one stream sample
*
* @param[in]    timeS   - Time from the recording start, s
* @param[in]    values  - Channel values as received ("nan" for no value)
* @return       File position of the row, -1 on error (errorString() tells why)
*/
////////////////////////////////////////////////////////////////////////////////
qint64 StreamRecorder::appendRow(const double timeS, const QStringList &values)
{
    QByteArray row = QByteArray::number( timeS, 'f', 3 );
    for ( const QString &value : values )
    {
        row += ',';
        const QString v = value.trimmed();
        if ( v.compare( QLatin1String( "nan" ), Qt::CaseInsensitive ) != 0 )
            row += v.toLatin1();
    }
    row += '\n';

    return write( row );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Append a gap: the stream stopped, the plot breaks the lines here
*
* @param[in]    timeS   - Time from the recording start, s
* @param[in]    columns - Number of value columns
* @return       File position of the row, -1 on error
*/
////////////////////////////////////////////////////////////////////////////////
qint64 StreamRecorder::appendGap(const double timeS, const int columns)
{
    QByteArray row = QByteArray::number( timeS, 'f', 3 );
    row += QByteArray( columns, ',' );
    row += '\n';

    return write( row );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Write one row
*
* @param[in]    row     - Row with its line end
* @return       File position of the row, -1 when not recording or on error
*/
////////////////////////////////////////////////////////////////////////////////
qint64 StreamRecorder::write(const QByteArray &row)
{
    if ( !m_file.isOpen()) return -1;

    const qint64 offset = m_file.pos();
    if ( m_file.write( row ) == row.size()) return offset;

    m_error = m_file.errorString();
    return -1;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
