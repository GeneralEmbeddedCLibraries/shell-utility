// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      SerialWorker.cpp
*@brief     Serial port worker - lives on a dedicated QThread
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup SERIALWORKER
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "SerialWorker.h"
#include "core/Common.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 *  RX line-assembly buffer maximum size (bytes).
 *
 *  If a \r\n terminator is never received the buffer would grow without bound.
 *  Once this limit is hit the oldest bytes are discarded so the worker stays
 *  responsive. Twice the longest par_info row (2048 bytes, string and byte
 *  array parameters), so a row that arrives in several chunks stays whole.
 */
static constexpr int k_rxBufMaxSize = 4096;

/**
 *  Expected line terminator sent by the device.
 */
static const QByteArray k_lineTerminator = "\r\n";

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Constructor
*
* @param[in]    parent  - Parent QObject (should be nullptr before moveToThread)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
SerialWorker::SerialWorker(QObject *parent)
    : QObject(parent)
{
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Destructor - closes port if still open
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
SerialWorker::~SerialWorker()
{
    if (m_port && m_port->isOpen())
        m_port->close();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Check whether a port is open
*
* @return   true when open
*/
////////////////////////////////////////////////////////////////////////////////
bool SerialWorker::isOpen() const
{
    return m_port && m_port->isOpen();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Lazily create QSerialPort the first time it is needed.
*
*           Called inside openPort(), which always runs in the worker thread,
*           so the port object is created in the correct thread affinity.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void SerialWorker::ensurePort()
{
    if (m_port)
        return;

    m_port = new QSerialPort(this);

    // Close like pyserial (reference Python tool): do not write the previous
    // port settings back before closing, as that toggles DTR/RTS
    m_port->setSettingsRestoredOnClose(false);

    connect(m_port, &QSerialPort::readyRead,
            this,   &SerialWorker::onReadyRead);

    connect(m_port, &QSerialPort::errorOccurred,
            this,   &SerialWorker::onErrorOccurred);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Open COM port slot (runs in worker thread via queued connection)
*
* @param[in]    portName    - Port name e.g. "COM3"
* @param[in]    baudRate    - Baud rate e.g. 115200
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void SerialWorker::openPort(const QString &portName, int baudRate)
{
    // Guard against double-open
    if (isOpen())
        return;

    ensurePort();

    m_port->setPortName(portName);
    m_port->setBaudRate(baudRate);
    m_port->setParity(QSerialPort::NoParity);
    m_port->setDataBits(QSerialPort::Data8);
    m_port->setStopBits(QSerialPort::OneStop);
    m_port->setFlowControl(QSerialPort::NoFlowControl);

    if (m_port->open(QIODevice::ReadWrite))
    {
        // Assert both DTR and RTS, as pyserial does by default. Qt leaves RTS
        // de-asserted without flow control; devices wiring these lines to
        // reset/boot pins or gating USB CDC traffic on them behave differently.
        m_port->setDataTerminalReady(true);
        m_port->setRequestToSend(true);
        m_rxBuffer.clear();
        emit portOpened(portName, baudRate);
    }
    else
    {
        emit errorOccurred(m_port->errorString());
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Close COM port slot (runs in worker thread via queued connection)
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void SerialWorker::closePort()
{
    if (isOpen())
    {
        m_port->close();
        emit portClosed(false);
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bytes of a command in plain-text mode
*
*           UTF-8 as always, except par_set: its value (a string parameter)
*           holds device font codes, one byte per character, so it is sent
*           as Latin-1. A par_set
*           with a character outside Latin-1 (only typed in the CLI; the PAR
*           page refuses it) stays UTF-8.
*
* @param[in]    cmd - Command string (without terminator)
* @return       Bytes with \r\n
*/
////////////////////////////////////////////////////////////////////////////////
QByteArray SerialWorker::encodeCommand(const QString &cmd)
{
    const QString line = cmd + "\r\n";

    if (cmd.startsWith(QLatin1String("par_set ")))
    {
        bool latin1 = true;
        for (const QChar c : cmd)
        {
            if (c.unicode() > 0xFF)
            {
                latin1 = false;
                break;
            }
        }

        if (latin1)
            return line.toLatin1();
    }

    return line.toUtf8();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Transmit a command string slot (runs in worker thread)
*
*           Appends \r\n terminator before writing. Never blocks — Qt buffers
*           the write internally and the readyWrite signal drains it.
*
* @param[in]    cmd - Command string (without terminator)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void SerialWorker::transmit(const QString &cmd)
{
    if (!isOpen())
        return;

    const QByteArray data = encodeCommand(cmd);
    const qint64 written = m_port->write(data);

    if (written > 0)
        emit bytesTransmitted(static_cast<int>(written));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    QSerialPort::readyRead handler (runs in worker thread)
*
*           Assembles lines and emits lineReceived / streamReceived.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void SerialWorker::onReadyRead()
{
    if (!isOpen())
        return;

    const QByteArray chunk = m_port->readAll();
    if (chunk.isEmpty())
        return;

    emit bytesReceived(chunk.size());

    m_rxBuffer.append(chunk);

    processBuffer();

    // Discard old bytes if the unterminated remainder grows past the limit
    // (device stuck without \r\n). Done after line extraction so a large
    // chunk of complete lines is never truncated.
    if (m_rxBuffer.size() > k_rxBufMaxSize)
        m_rxBuffer.remove(0, m_rxBuffer.size() - k_rxBufMaxSize);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Check that received bytes are a text line, not binary data
*
*           Binary data contains control bytes and would show as garbage in
*           the CLI console. Bytes 0x80..0xFF that are not valid
*           UTF-8 are text: string parameters hold device font codes, so
*           such a line is decoded as Latin-1 (CommonDecodeLine).
*
* @param[in]    raw - Line bytes without terminator
* @return       true when the line is printable text
*/
////////////////////////////////////////////////////////////////////////////////
bool SerialWorker::isTextLine(const QByteArray &raw)
{
    for (const char c : raw)
    {
        const uint8_t b = static_cast<uint8_t>(c);

        if ((b < 0x20 && b != '\t') || b == 0x7F)
            return false;
    }

    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Extract and emit all complete lines from m_rxBuffer
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void SerialWorker::processBuffer()
{
    while (true)
    {
        const int idx = m_rxBuffer.indexOf(k_lineTerminator);
        if (idx < 0)
            break;

        const QByteArray raw = m_rxBuffer.left(idx);
        m_rxBuffer.remove(0, idx + k_lineTerminator.size());

        if (raw.isEmpty() || !isTextLine(raw))
            continue;

        const QString line = CommonDecodeLine(raw);

        if (CommonIsReceivedNewLineStream(line))
            emit streamReceived(line);
        else
            emit lineReceived(line);
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    QSerialPort::errorOccurred handler (runs in worker thread)
*
*           ResourceError means the device was physically disconnected.
*           All other non-zero errors are forwarded as informational.
*
* @param[in]    error - Serial port error type
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void SerialWorker::onErrorOccurred(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError)
        return;

    if (error == QSerialPort::ResourceError)
    {
        // Device unexpectedly removed
        if (m_port->isOpen())
            m_port->close();

        emit portClosed(true);
    }
    else
    {
        emit errorOccurred(m_port->errorString());
    }
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
