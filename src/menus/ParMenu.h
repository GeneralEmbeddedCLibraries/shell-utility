// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ParMenu.h
*@brief     Device Parameters Settings Menu
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PARMENU_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef PARMENU_H
#define PARMENU_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QList>
#include <QPair>
#include <QSet>
#include <QTimer>
#include <QElapsedTimer>
#include <QStringList>
#include <QPushButton>
#include <stdint.h>

#include "core/Parameter.h"
#include "core/ParameterGroupes.h"

////////////////////////////////////////////////////////////////////////////////
// ParMenu class
////////////////////////////////////////////////////////////////////////////////

namespace Ui {
class ParMenu;
}

class ToggleSwitch;
class QGridLayout;
class QMenu;
class QRegularExpressionValidator;
class QVariantAnimation;
class ParTreeView;

class ParMenu : public QWidget
{
    Q_OBJECT

////////////////////////////////////////////////////////////////////////////////
//  Public Methods/Members
////////////////////////////////////////////////////////////////////////////////
public:
    explicit ParMenu(QWidget *parent = nullptr);
    ~ParMenu();

    int getNumberOfParams(void) const;

    // A PAR or CTRL command waits for its response (CLI hides those lines)
    bool waitsForResponse(void) const;

    QPushButton *popOutButton (void) const { return m_popOutBtn; }

////////////////////////////////////////////////////////////////////////////////
//  Private Methods/Members
////////////////////////////////////////////////////////////////////////////////
private:
    Ui::ParMenu *ui;

    // Takes the page into its own window (handled by MainWindow)
    QPushButton *m_popOutBtn = nullptr;

    // Active command state for response parser
    uint8_t g_par_cmd = 0;      // ePAR_CMD_IDLE

    QColor row_fg_prev;
    QColor row_bg_prev;
    QFont  row_font_prev;

    // Device parameters, kept while the port is closed
    QVector<Parameter> params;

    // Rows of the par_info read in progress, replace params at ;END
    QVector<Parameter> readParams;

    bool portOpen = false;

    // Tree view (Settings page, Parameter view), shown instead of the table
    // and its detail card; both show the same parameters
    ParTreeView * parTree  = nullptr;

    // Toolbar (search, Show only changed, Export, Import, Read All, Store All,
    // pop-out): a row above the table, or a card above the tree's details
    QWidget     * parToolbar     = nullptr;
    QGridLayout * parToolbarGrid = nullptr;

    // Hide groups (in the toolbar, below Show only changed in tree view)
    ToggleSwitch * hideGroupsSwitch = nullptr;
    void          arrangeToolbar (const bool tree);
    bool          treeView = false;

    // Numbers only in the table's value field
    QRegularExpressionValidator * parWriteValidator = nullptr;
    // Value field of the form; a string or byte array widens it, left aligned
    Qt::Alignment parWriteAlign;
    int           parWriteMaxWidth = 0;

    // Selected parameter, kept when the view changes or the list is read again
    QString selectedParId;

    // Parameter of the par_get / par_set waiting for its response
    QString activeParId;

    // par_set writes while another PAR command waits (ID, value), one per parameter
    QList<QPair<QString, QString>> writeQueue;
    QTimer * writeQueueTimer = nullptr;

    // Names of collapsed parameter groupes, kept over table rebuilds
    QSet<QString> collapsedGroupes;

    // Collapse all and expand all buttons in the column titles
    QPushButton * collapseAllBtn = nullptr;
    QPushButton * expandAllBtn   = nullptr;

    // Groupe collapse/expand animation
    QVariantAnimation * groupeAnim;
    int                 groupeAnimRow       = -1;       // Groupe row, -1 if none
    bool                groupeAnimCollapse  = false;
    QList<int>          groupeAnimRows;                 // Parameter rows of the groupe
    QList<int>          groupeAnimHeights;              // Their full heights

    const Parameter * getParameterFromTable  (const int row) const;
    const QString     getParameterIdFromTable(const int row) const;
    const Parameter * getParameterById       (const QString &parId) const;

    // Parameter table manipulation helpers
    void clearTable                 (void);
    void appendParameterToTable     (const Parameter &par);
    void appendGroupeToTable        (const ParameterGroupe &groupe);
    void buildTable                 (const bool onlyChanged);
    QVector<bool> tableRowsHidden   (QVector<bool> *match) const;
    QString groupeKeyOfRow          (const int row) const;
    int  groupeLevelOfRow           (const int row) const;
    void showTable                  (void);
    void showTableOnlyChanged       (void);
    void repaintTable               (void);
    void setTableItemBg             (const int row, const int col, const QColor color);
    void setTableRowBg              (const int row, const QColor color);
    void setTableItemFg             (const int row, const int col, const QColor color);
    void setTableRowFg              (const int row, const QColor color);
    void setTableItemFont           (const int row, const int col, const QFont font);
    void setTableRowFont            (const int row, const QFont font);
    void paintSelectedRow           (const int row);
    bool isTableRowParameterGroupe  (const int row) const;
    bool isTableRowParameter        (const int row) const;
    void showParameters             (void);
    void readParameter              (const QString &parId);
    void writeParameter             (const QString &parId, const QString &value);
    void sendQueuedWrite            (void);
    void showParameterValue         (const QString &parId, const QString &value);
    void setDisplayFormat           (const QString &parId, const int format);
    void flashParameter             (const QString &parId, const QColor &color);
    void execParameterMenu          (const QString &parId, const QPoint &globalPos);
    void showControlMenu            (const QString &parId, const QRect &buttonRect);
    static QList<int> controlTypes  (const Parameter &par);
    static void addControlActions   (QMenu *menu, const QList<int> &types);
    void toggleGroupe               (const int row);
    void collapseAllGroupes         (void);
    void expandAllGroupes           (void);
    void applyAllGroupes            (void);
    void clearSelection             (void);
    void animateGroupe              (const int row, const bool collapse);
    void groupeAnimStep             (const QVariant &value);
    void groupeAnimEnd              (void);
    void applyCollapsedGroupes      (void);
    int  rowHeightFor               (const int row) const;
    void fitRowHeights              (void);
    bool matchesSearch              (const int row, const QString &groupe, const QString &text) const;
    void searchChanged              (void);

    // Button flash timers
    QTimer *readAllBtn_timer;
    void readAllBtnTimerExpire   (void);

    QTimer *storeAllBtn_timer;
    void storeAllBtnTimerExpire  (void);

    QTimer *readWritePar_timer;

    // Search runs after typing pauses
    QTimer *searchTimer;

    // CSV import: queued (ID, value) writes, one at a time
    QList<QPair<QString, QString>> importQueue;
    QString importId;                   // ID of the write in progress
    int     importOk     = 0;
    int     importFailed = 0;
    QTimer *importTimer  = nullptr;     // Response timeout of one write
    QString fileDir;                    // Folder of last export/import

    // CTRL page requests (ID, value; empty value: read), one at a time.
    // Responses carry no ID, so a request is sent only when no other
    // command of this page waits for its response.
    QList<QPair<QString, QString>> controlQueue;
    QString       controlId;            // ID of the request in progress
    bool          controlWrite   = false;
    bool          controlPending = false;
    QTimer       *controlTimer   = nullptr;     // Response timeout, or retry while busy
    QElapsedTimer parCmdActivity;               // Last command sent or line received
    QSet<QString> controlIds;                   // Parameters with a control

    // Display as HEX/BIN by parameter ID (DEC is not kept). Lasts for the
    // session: reads, writes and Read All keep the format.
    QHash<QString, int> displayFormat;

    bool parCommandPending  (void) const;
    void sendNextControl    (void);
    void controlResponse    (const QString &line);
    void parseLine          (const QString &line);

    void sendNextImport     (void);
    void importResponse     (const QString &line);
    void finishImport       (bool aborted);
    int  findTableRow       (const QString &parId) const;
    void readWriteParTimerExpire (void);

    // Mouse / context-menu handlers
    void cellClicked            (int row, int column);
    void cellDoubleClicked      (int row, int column);
    void updateParamInfoLabel   (const Parameter &p);
    void showContextMenu        (const QPoint &pos);

////////////////////////////////////////////////////////////////////////////////
//  Signals
////////////////////////////////////////////////////////////////////////////////
signals:
    void transmitCommand(const QString &cmd);
    void printCommand   (const QString &text);
    void addToWatch     (Parameter *par);
    void addToControl          (const Parameter &par, const int type);
    void removeFromControl     (const QString &parId);
    void parametersLoaded      (const QVector<Parameter> &params);
    void parameterValueChanged (const QString &parId, const QString &value);
    void controlRequestFailed  (const QString &parId);

////////////////////////////////////////////////////////////////////////////////
//  Slots
////////////////////////////////////////////////////////////////////////////////
public slots:
    void enableAllWidgets   (void);
    void disableAllWidgets  (void);
    void newLineReceived    (const QString &line);
    void watchInfoRead      (const QString &parId);
    void controlRequest     (const QString &parId, const QString &value);
    void setControlIds      (const QStringList &parIds);
    void setTreeView        (const bool on);
    void saveLayout         (void);
    void watchAddResult     (const QString &parId, const int result);

private slots:
    void on_readAllParBtn_clicked();
    void on_storeAllParBtn_clicked();
    void on_parWriteValue_returnPressed();
    void on_exportParBtn_clicked();
    void on_importParBtn_clicked();
    void on_showOnlyChanged_checkStateChanged(const Qt::CheckState &arg1);
};

#endif // PARMENU_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
