// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      SerialWorker.h
*@brief     Serial port worker - lives on a dedicated QThread
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup SERIALWORKER_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef SERIALWORKER_H
#define SERIALWORKER_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QObject>
#include <QSerialPort>
#include <QByteArray>

////////////////////////////////////////////////////////////////////////////////
// SerialWorker class
////////////////////////////////////////////////////////////////////////////////

/**
 *  All QSerialPort I/O runs exclusively on the thread this object is moved to.
 *  Cross-thread communication with the UI uses queued signal/slot connections
 *  only — no mutexes or shared mutable state needed.
 *
 *  Lifetime:
 *    - Create in the UI thread (no parent).
 *    - moveToThread(workerThread) before starting the thread.
 *    - QSerialPort is created lazily inside openPort(), so it is always
 *      constructed in the worker thread.
 */
class SerialWorker : public QObject
{
    Q_OBJECT

public:
    explicit SerialWorker(QObject *parent = nullptr);
    ~SerialWorker();

    // Bytes sent for a command, line termination included
    static QByteArray encodeCommand (const QString &cmd, const QByteArray &termination);

public slots:
    void openPort    (const QString &portName, int baudRate);
    void closePort   ();
    void transmit    (const QString &cmd);
    void setLineTermination (const QByteArray &termination);

signals:
    void portOpened       (const QString &portName, int baudRate);
    void portClosed       (bool lost);     // lost: device removed, not closed on request
    void errorOccurred    (const QString &errorText);

    // Every non-stream line received from the device
    void lineReceived     (const QString &line);

    // Lines classified as stream (numeric / nan) data
    void streamReceived   (const QString &line);

    void bytesReceived    (int count);
    void bytesTransmitted (int count);

private slots:
    void onReadyRead     ();
    void onErrorOccurred (QSerialPort::SerialPortError error);

private:
    QSerialPort *m_port = nullptr;
    QByteArray   m_rxBuffer;
    QByteArray   m_termination = "\r\n";    // Of sent and received lines

    bool isOpen        () const;
    void ensurePort    ();
    void processBuffer ();
    static bool isTextLine (const QByteArray &raw);
};

#endif // SERIALWORKER_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
