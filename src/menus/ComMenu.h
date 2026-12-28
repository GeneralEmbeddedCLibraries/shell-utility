// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ComMenu.h
*@brief     Communication Settings Menu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup COMMENU_API
* @{ <!-- BEGIN GROUP -->
*
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef COMMENU_H
#define COMMENU_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QHash>
#include <QSet>
#include <QThread>
#include <QTimer>
#include <QtSerialPort/QSerialPortInfo>

#include "comm/SerialWorker.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

namespace Ui {
class ComMenu;
}

////////////////////////////////////////////////////////////////////////////////
// ComMenu class
////////////////////////////////////////////////////////////////////////////////

/**
 *  ComMenu is a pure UI widget. All serial I/O is delegated to SerialWorker
 *  which lives on m_workerThread. ComMenu re-emits the worker's signals as
 *  its own public signals so the rest of the application is unaffected.
 */
class ComMenu : public QWidget
{
    Q_OBJECT

////////////////////////////////////////////////////////////////////////////////
//  Public Methods/Members
////////////////////////////////////////////////////////////////////////////////
public:
    explicit ComMenu(QWidget *parent = nullptr);
    ~ComMenu();

    int  getRxCnt      (void) const;
    int  getTxCnt      (void) const;
    bool isComPortOpen (void) const;
    void resetCounters (void);

////////////////////////////////////////////////////////////////////////////////
//  Private Methods/Members
////////////////////////////////////////////////////////////////////////////////
private:
    Ui::ComMenu *ui;

    // Table interaction handlers
    void cellClicked       (int row, int column);
    void cellDoubleClicked (int row, int column);

    // 1 s port-table refresh + auto-reconnect timer
    void timerExpire       (void);
    void portsScanned      (void);

    // Connect/Disconnect button handler
    void connectBtnPressed (void);

    // Worker dispatch helpers (called from UI thread, execute in worker thread)
    void checkPortAccess  (const QString &portName);
    void requestOpenPort  (const QString &portName);
    void requestClosePort (void);
    void userClosePort    (void);
    void applyBaudrate    (void);

protected:
    void showEvent        (QShowEvent *event) override;
    bool eventFilter      (QObject *obj, QEvent *event) override;

private:
    void updatePortAges   (void);
    void repaintPortTable (void);

    // Worker + its thread
    SerialWorker *m_worker       = nullptr;
    QThread      *m_workerThread = nullptr;

    // Refresh timer for port table
    QTimer       *m_refreshTimer = nullptr;

    // Port scan thread (one at a time) and its result
    QThread                  *m_scanThread = nullptr;
    QVector<QVector<QString>> m_scanResult;

    // Port state tracked on UI thread (updated by worker signals via queued slots)
    bool    m_portOpen       = false;
    int     m_rxCnt          = 0;
    int     m_txCnt          = 0;
    int     m_comTableRowSel = -1;
    QString m_lastPortName;
    int     m_baudrate       = 115200;     // Used for the next open

    // Ports of the last scan, and the scan each port appeared in (higher is
    // newer): the table marks the port of the newest scan
    QSet<QString>       m_knownPorts;
    QHash<QString, int> m_portSeen;
    int                 m_portScanCount = 0;

////////////////////////////////////////////////////////////////////////////////
//  Signals
////////////////////////////////////////////////////////////////////////////////
signals:
    // ----- Public signals consumed by MainWindow / other pages -----
    void ComPortOpen                  (const QString name, const int baudrate);
    void ComPortClosed                (void);
    void ComPortLost                  (const QString name);   // After ComPortClosed, device removed
    void ComPortNewLineReceived       (const QString &line);   // all lines → CLI display
    void ComPortNewLineReceivedNormal (const QString &line);   // non-stream → PAR / PLOT
    void ComPortNewLineReceivedStream (const QString &line);   // stream data → PLOT

////////////////////////////////////////////////////////////////////////////////
//  Slots
////////////////////////////////////////////////////////////////////////////////
public slots:
    void ComPortTransmit    (const QString cmd);
    void setLineTermination (const QByteArray &termination);

private slots:
    void onPortOpened          (const QString &portName, int baudRate);
    void onPortClosed          (bool lost);
    void onBytesReceived       (int count);
    void onBytesTransmitted    (int count);
};

#endif // COMMENU_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
