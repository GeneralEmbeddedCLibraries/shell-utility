// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ComMenu.cpp
*@brief     Communication Settings Menu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup "COM_MENU"
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "ComMenu.h"
#include "ui_ComMenu.h"

#include <stdint.h>
#include <QDebug>
#include <QtSerialPort/QSerialPortInfo>
#include <QGroupBox>
#include <QIntValidator>
#include <QLineEdit>
#include <QLabel>
#include <QVBoxLayout>

#ifdef Q_OS_LINUX
#include <QFileInfo>
#include <QMessageBox>
#endif

#include "GuiCommon.h"
#include "core/Common.h"
#include "core/AppSettings.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

/**
 *  Port table refresh interval (also the auto-reconnect poll interval).
 *
 *  Unit: ms
 */
#define COMMENU_TABLE_REFRESH_MS    ( 1000 )

// Baud rates offered in the list, and the highest one that can be typed
static constexpr int COMMENU_BAUDRATES[] = { 9600, 19200, 38400, 57600, 115200, 230400,
                                             460800, 921600, 1000000, 2000000 };
#define COMMENU_BAUDRATE_MAX        ( 20000000 )

/**
 * @brief COM table columns
 */
typedef enum
{
    eComMenuTable_Name = 0,     /**< Port name column */
    eComMenuTable_Desc,         /**< Description column */
    eComMenuTable_Man,          /**< Manufacturer column */

    eComMenuTableNumOf,
} ComMenuTableColOpt_t;

////////////////////////////////////////////////////////////////////////////////
// Static (file-scope) table helper functions
////////////////////////////////////////////////////////////////////////////////

static void ComMenu_ComTableSetRowBackground(const QTableWidget *table, int row, const QColor color)
{
    for (int col = 0; col < eComMenuTableNumOf; col++)
        table->item(row, col)->setBackground(QBrush(color));
}

static void ComMenu_ComTableSetRowForeground(const QTableWidget *table, int row, const QColor color)
{
    for (int col = 0; col < eComMenuTableNumOf; col++)
        table->item(row, col)->setForeground(QBrush(color));
}

static void ComMenu_ComTableSetRowFont(const QTableWidget *table, int row, const QFont &font)
{
    for (int col = 0; col < eComMenuTableNumOf; col++)
        table->item(row, col)->setFont(font);
}

// Port rows: the table stripes; the port plugged in last on accent dark
static void ComMenu_ComTableRepaint(const QTableWidget *table)
{
    for (int row = 0; row < table->rowCount(); row++)
    {
        ComMenu_ComTableSetRowBackground(table, row, (row & 1) ? GUICOMMON_TABLE_BG_ODD : GUICOMMON_TABLE_BG_EVEN);
        ComMenu_ComTableSetRowForeground(table, row, GUICOMMON_TABLE_FG_NORMAL);
        ComMenu_ComTableSetRowFont(table, row, GUICOMMON_TABLE_FONT_NORMAL);

        for (int col = 0; col < eComMenuTableNumOf; col++)
            table->item(row, col)->setToolTip(QString());
    }
}

static void ComMenu_ComTablePaintSelectedRow(const QTableWidget *table, int row)
{
    ComMenu_ComTableSetRowBackground(table, row, GUICOMMON_TABLE_BG_SEL);
    ComMenu_ComTableSetRowForeground(table, row, GUICOMMON_TABLE_FG_SEL);
    ComMenu_ComTableSetRowFont(table, row, GUICOMMON_TABLE_FONT_SEL);
}

// Mark the port plugged in last (newest scan after the first one) on accent
// dark. At startup (all ports from the first scan) none is marked.
static void ComMenu_ComTablePaintNewest(const QTableWidget *table, const QHash<QString, int> &seen)
{
    int newest = 0;
    for (const int scan : seen)
        newest = qMax(newest, scan);

    if (newest <= 1)
        return;

    for (int row = 0; row < table->rowCount(); row++)
    {
        if (seen.value(table->item(row, eComMenuTable_Name)->text()) != newest)
            continue;

        ComMenu_ComTableSetRowBackground(table, row, GUICOMMON_BRAND_ACCENT_DARK);

        for (int col = 0; col < eComMenuTableNumOf; col++)
            table->item(row, col)->setToolTip("Most recently connected port");
    }
}

static QVector<QVector<QString>> ComMenu_ScanPorts(void)
{
    // Port rows (name, description, manufacturer)
    QVector<QVector<QString>> ports;

    for (const QSerialPortInfo &portInfo : QSerialPortInfo::availablePorts())
    {
        const QString name = portInfo.portName();
        const QString desc = portInfo.description();
        const QString man  = portInfo.manufacturer();

        // Skip ports with no name or description — they are usually phantom entries
        if (name.isEmpty() || desc.isEmpty())
            continue;

        ports.append({ name, desc, man });
    }

    return ports;
}

static void ComMenu_ComTableRefresh(QTableWidget *table, const QVector<QVector<QString>> &ports)
{
    // Unchanged list: keep the table as it is
    bool same = (ports.size() == table->rowCount());
    for (int row = 0; same && row < ports.size(); row++)
    {
        for (int col = 0; col < eComMenuTableNumOf; col++)
            same = same && (table->item(row, col)->text() == ports[row][col]);
    }
    if (same)
        return;

    table->setRowCount(0);

    for (const QVector<QString> &cols : std::as_const(ports))
    {
        const int row = table->rowCount();
        table->insertRow(row);

        for (int col = 0; col < eComMenuTableNumOf; col++)
        {
            QTableWidgetItem *item = new QTableWidgetItem(cols[col]);
            item->setFlags(Qt::ItemIsEnabled);
            item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            item->setForeground(GUICOMMON_TABLE_FG_NORMAL);
            item->setFont(GUICOMMON_TABLE_FONT_NORMAL);
            table->setItem(row, col, item);
        }
    }

    ComMenu_ComTableRepaint(table);
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup COM_MENU_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ComMenu Constructor
*
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
ComMenu::ComMenu(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ComMenu)
{
    ui->setupUi(this);

    // --- Table setup ---
    connect(ui->comPortTableWidget, &QTableWidget::cellClicked,
            this, &ComMenu::cellClicked);
    connect(ui->comPortTableWidget, &QTableWidget::cellDoubleClicked,
            this, &ComMenu::cellDoubleClicked);
    connect(ui->connectBtn, &QPushButton::pressed,
            this, &ComMenu::connectBtnPressed);

    ui->comPortTableWidget->horizontalHeader()->setSectionResizeMode(eComMenuTable_Desc, QHeaderView::Stretch);
    ui->comPortTableWidget->horizontalHeader()->setSectionResizeMode(eComMenuTable_Man,  QHeaderView::Stretch);
    ui->comPortTableWidget->setColumnCount(eComMenuTableNumOf);
    ui->comPortTableWidget->setHorizontalHeaderLabels({" Name", " Description", " Manufacturer"});
    ui->comPortTableWidget->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    ui->comPortTableWidget->setShowGrid(false);
    ComMenu_ComTableRefresh(ui->comPortTableWidget, ComMenu_ScanPorts());
    updatePortAges();

    // User settings: baud rate and Reconnect automatically (not the port,
    // it follows the connected device)
    for (const int rate : COMMENU_BAUDRATES)
        ui->baudrateComboBox->addItem(QString::number(rate));

    // Any other rate can be typed; no completer, it would turn 960 into 9600
    ui->baudrateComboBox->setCompleter(nullptr);
    ui->baudrateComboBox->setValidator(new QIntValidator(1, COMMENU_BAUDRATE_MAX, this));
    ui->baudrateComboBox->setCurrentText(AppSettings::value(AppSettingsKey::ComBaudrate, m_baudrate).toString());
    applyBaudrate();

    connect(ui->baudrateComboBox, &QComboBox::activated, this, &ComMenu::applyBaudrate);
    connect(ui->baudrateComboBox->lineEdit(), &QLineEdit::editingFinished, this, &ComMenu::applyBaudrate);

    // Without a valid number editingFinished does not come: back to the last one
    ui->baudrateComboBox->lineEdit()->installEventFilter(this);
    AppSettings::bindSwitch(ui->autoConnect, AppSettingsKey::ComAutoConnect);

    // --- 1 s refresh timer (port table + auto-reconnect) ---
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    connect(m_refreshTimer, &QTimer::timeout, this, &ComMenu::timerExpire);
    m_refreshTimer->start(COMMENU_TABLE_REFRESH_MS);

    // --- Serial worker on its own thread ---
    m_worker = new SerialWorker();          // no parent — will be moved to thread
    m_workerThread = new QThread(this);
    m_worker->moveToThread(m_workerThread);

    // Worker → ComMenu state management (queued, UI thread)
    connect(m_worker, &SerialWorker::portOpened,
            this,     &ComMenu::onPortOpened);
    connect(m_worker, &SerialWorker::portClosed,
            this,     &ComMenu::onPortClosed);
    connect(m_worker, &SerialWorker::bytesReceived,
            this,     &ComMenu::onBytesReceived);
    connect(m_worker, &SerialWorker::bytesTransmitted,
            this,     &ComMenu::onBytesTransmitted);

    // Worker → ComMenu public signals (signal-to-signal, queued across thread)
    //
    // Both lineReceived and streamReceived feed ComPortNewLineReceived so that
    // CliMenu sees every line from the device regardless of its classification.
    // Connected first: each line reaches the CLI before the pages handle it
    // (MainWindow decides there whether a page waits for it).
    connect(m_worker, &SerialWorker::lineReceived,
            this,     &ComMenu::ComPortNewLineReceived);
    connect(m_worker, &SerialWorker::streamReceived,
            this,     &ComMenu::ComPortNewLineReceived);

    // Non-stream lines go to ParMenu and PlotMenu::newLineReceived
    connect(m_worker, &SerialWorker::lineReceived,
            this,     &ComMenu::ComPortNewLineReceivedNormal);

    // Stream lines go to PlotMenu::newLineReceivedStream
    connect(m_worker, &SerialWorker::streamReceived,
            this,     &ComMenu::ComPortNewLineReceivedStream);

    // Clean up the worker object when the thread finishes
    connect(m_workerThread, &QThread::finished,
            m_worker,       &QObject::deleteLater);

    m_workerThread->start();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    ComMenu Destructor
*
*           Gracefully closes the port and stops the worker thread before
*           tearing down the UI.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
ComMenu::~ComMenu()
{
    // A running port scan cannot be aborted, wait for it
    if (m_scanThread)
    {
        m_scanThread->wait();
        delete m_scanThread;
    }

    if (m_workerThread && m_workerThread->isRunning())
    {
        // Ask the worker to close the port while the event loop is still alive.
        // BlockingQueuedConnection ensures the close completes before we quit.
        QMetaObject::invokeMethod(m_worker, [this](){
            m_worker->closePort();
        }, Qt::BlockingQueuedConnection);

        m_workerThread->quit();
        m_workerThread->wait(2000);
    }

    delete ui;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get number of received bytes
*
* @return   Number of received bytes since last port open or resetCounters
*/
////////////////////////////////////////////////////////////////////////////////
int ComMenu::getRxCnt() const
{
    return m_rxCnt;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get number of transmitted bytes
*
* @return   Number of transmitted bytes since last port open or resetCounters
*/
////////////////////////////////////////////////////////////////////////////////
int ComMenu::getTxCnt() const
{
    return m_txCnt;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the received and transmitted byte counters to zero
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::resetCounters(void)
{
    m_rxCnt = 0;
    m_txCnt = 0;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Is COM port currently open
*
* @return   True if open
*/
////////////////////////////////////////////////////////////////////////////////
bool ComMenu::isComPortOpen() const
{
    return m_portOpen;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Single-click on port table cell — select row
*
* @param[in]    row     - Clicked row
* @param[in]    column  - Clicked column (unused)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::cellClicked(int row, int column)
{
    (void)column;

    m_comTableRowSel = row;
    repaintPortTable();

    ui->comPortLineEdit->setText(ui->comPortTableWidget->item(row, 0)->text());

    m_refreshTimer->start(COMMENU_TABLE_REFRESH_MS);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Double-click on port table cell — connect to that port
*
* @param[in]    row     - Double-clicked row
* @param[in]    column  - Double-clicked column (unused)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::cellDoubleClicked(int row, int column)
{
    (void)column;

    const QString comName = ui->comPortTableWidget->item(row, 0)->text();

    if (m_portOpen)
        userClosePort();
    else
    {
        applyBaudrate();
        checkPortAccess(comName);
        requestOpenPort(comName);
    }

    m_refreshTimer->start(COMMENU_TABLE_REFRESH_MS);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    1 s timer callback — refreshes port table and handles auto-reconnect
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::timerExpire()
{
    const bool reconnect = ui->autoConnect->isChecked() && !m_portOpen && !m_lastPortName.isEmpty();

    // Port enumeration is slow on Windows (100 ms and more with Bluetooth
    // ports), so ports are scanned in a separate thread and only while this
    // page is shown or a reconnect is pending. One scan at a time.
    if ((isVisible() || reconnect) && !m_scanThread)
    {
        m_scanThread = QThread::create([this](){ m_scanResult = ComMenu_ScanPorts(); });
        connect(m_scanThread, &QThread::finished, this, &ComMenu::portsScanned);
        m_scanThread->start();
    }

    m_refreshTimer->start(COMMENU_TABLE_REFRESH_MS);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Port scan thread finished — update table, handle auto-reconnect
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::portsScanned()
{
    m_scanThread->deleteLater();
    m_scanThread = nullptr;

    ComMenu_ComTableRefresh(ui->comPortTableWidget, m_scanResult);
    updatePortAges();
    repaintPortTable();

    // Auto-reconnect: the last port reappeared in the scan, try to open it
    const bool reconnect = ui->autoConnect->isChecked() && !m_portOpen && !m_lastPortName.isEmpty();

    if (reconnect && m_knownPorts.contains(m_lastPortName))
        requestOpenPort(m_lastPortName);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Page shown — scan ports right away instead of on the next tick
*
* @param[in]    event   - Show event
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    timerExpire();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Connect/Disconnect button pressed handler
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::connectBtnPressed()
{
    const QString comName = ui->comPortLineEdit->text();

    if (m_portOpen)
    {
        userClosePort();
    }
    else
    {
        applyBaudrate();
        checkPortAccess(comName);
        requestOpenPort(comName);
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Close the port on user request (button or table double-click)
*
*           Disables auto-reconnect on intentional user disconnect so the app
*           does not immediately re-open the port after the user closed it.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::userClosePort()
{
    ui->autoConnect->setChecked(false);
    requestClosePort();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Track in which scan each port appeared
*
*           Ports present at startup share the first scan. A port that
*           disappears is forgotten, so unplug and replug makes it the
*           newest again.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::updatePortAges()
{
    const QTableWidget *table = ui->comPortTableWidget;
    QSet<QString> ports;

    for (int row = 0; row < table->rowCount(); row++)
        ports.insert(table->item(row, eComMenuTable_Name)->text());

    m_portScanCount++;

    for (const QString &port : std::as_const(ports))
    {
        if (!m_portSeen.contains(port))
            m_portSeen.insert(port, m_portScanCount);
    }

    for (auto it = m_portSeen.begin(); it != m_portSeen.end(); )
    {
        if (ports.contains(it.key()))
            ++it;
        else
            it = m_portSeen.erase(it);
    }

    m_knownPorts = ports;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Repaint port table: stripes, newest port, selected row
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::repaintPortTable()
{
    QTableWidget *table = ui->comPortTableWidget;

    ComMenu_ComTableRepaint(table);
    ComMenu_ComTablePaintNewest(table, m_portSeen);

    if (m_comTableRowSel >= 0 && m_comTableRowSel < table->rowCount())
        ComMenu_ComTablePaintSelectedRow(table, m_comTableRowSel);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Linux: tell the user when the account may not use the serial port
*
*           Serial ports belong to group dialout, which a new account is not
*           in. Only on a click, not on automatic reconnect.
*
* @param[in]    portName    - Port name (e.g. "ttyUSB0")
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::checkPortAccess(const QString &portName)
{
#ifdef Q_OS_LINUX
    const QFileInfo device(portName.startsWith('/') ? portName : "/dev/" + portName);

    if (device.exists() && !(device.isReadable() && device.isWritable()))
    {
        QMessageBox::warning(window(), "Serial port",
            QString("Your account may not use %1.\n\nRun this command once in a terminal, then restart the computer:\n\n"
                    "sudo usermod -aG %2 $USER").arg(device.filePath(), device.group().isEmpty() ? QString("dialout") : device.group()));
    }
#else
    Q_UNUSED(portName);
#endif
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Take the shown baud rate and save it, or show the last one again
*           when it is not a valid number
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::applyBaudrate()
{
    bool      ok   = false;
    const int rate = ui->baudrateComboBox->currentText().toInt(&ok);

    if (ok && rate > 0 && rate <= COMMENU_BAUDRATE_MAX && rate != m_baudrate)
    {
        m_baudrate = rate;
        AppSettings::setValue(AppSettingsKey::ComBaudrate, QString::number(rate));
    }

    const QString text = QString::number(m_baudrate);
    if (ui->baudrateComboBox->currentText() != text)
        ui->baudrateComboBox->setCurrentText(text);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Baud rate field left: apply it, also when it is empty
*
* @param[in]    obj     - Watched object
* @param[in]    event   - Event
* @return   false, the event is passed on
*/
////////////////////////////////////////////////////////////////////////////////
bool ComMenu::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::FocusOut)
        applyBaudrate();

    return QWidget::eventFilter(obj, event);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Queue an open-port request to the worker thread
*
* @param[in]    portName    - Port name (e.g. "COM3")
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::requestOpenPort(const QString &portName)
{
    if (portName.trimmed().isEmpty())
        return;

    // Not read from the field: an automatic reconnect may come while typing
    const int baudRate = m_baudrate;

    QMetaObject::invokeMethod(m_worker, [this, portName, baudRate](){
        m_worker->openPort(portName, baudRate);
    }, Qt::QueuedConnection);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Queue a close-port request to the worker thread
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::requestClosePort()
{
    QMetaObject::invokeMethod(m_worker, [this](){
        m_worker->closePort();
    }, Qt::QueuedConnection);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Transmit a command string — public slot
*
*           Sent as text + CR LF by SerialWorker::transmit() on the worker
*           thread, never blocks the UI thread.
*
* @param[in]    cmd - Command string (without terminator)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::ComPortTransmit(const QString cmd)
{
    QMetaObject::invokeMethod(m_worker, [this, cmd](){
        m_worker->transmit(cmd);
    }, Qt::QueuedConnection);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the line termination (Settings page), also while connected
*
* @param[in]    termination - Bytes that end a sent and a received line
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::setLineTermination(const QByteArray &termination)
{
    QMetaObject::invokeMethod(m_worker, [this, termination](){
        m_worker->setLineTermination(termination);
    }, Qt::QueuedConnection);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Worker signal: port successfully opened — private slot
*
* @param[in]    portName    - Opened port name
* @param[in]    baudRate    - Active baud rate
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::onPortOpened(const QString &portName, int baudRate)
{
    m_portOpen     = true;
    m_lastPortName = portName;

    resetCounters();

    ui->connectBtn->setText("Disconnect");
    ui->baudrateComboBox->setEnabled(false);

    emit ComPortOpen(portName, baudRate);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Worker signal: port closed (normal or ResourceError) — private slot
*
* @param[in]    lost    - Device removed (cable pulled), not closed on request
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::onPortClosed(bool lost)
{
    m_portOpen = false;

    ui->connectBtn->setText("Connect");
    ui->baudrateComboBox->setEnabled(true);

    emit ComPortClosed();

    if (lost)
        emit ComPortLost(m_lastPortName);
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Worker signal: bytes received counter update — private slot
*
* @param[in]    count   - Number of bytes just received
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::onBytesReceived(int count)
{
    m_rxCnt += count;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Worker signal: bytes transmitted counter update — private slot
*
* @param[in]    count   - Number of bytes just transmitted
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void ComMenu::onBytesTransmitted(int count)
{
    m_txCnt += count;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
