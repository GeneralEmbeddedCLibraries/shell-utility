// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ParTreeView.h
*@brief     PAR page tree view: parameter groupes and a detail panel
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PARTREEVIEW_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef PARTREEVIEW_H
#define PARTREEVIEW_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QPersistentModelIndex>
#include <QHash>
#include <QSet>
#include <QSlider>
#include <functional>

#include "core/Parameter.h"

class QGroupBox;
class QLabel;
class QVBoxLayout;
class QLineEdit;
class QPushButton;
class QRegularExpressionValidator;
class QSplitter;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;

////////////////////////////////////////////////////////////////////////////////
// ParTreeView_Slider class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Slider of the detail panel: marks the default value on its groove.
 *  The mouse wheel moves it on hover, without a click first.
 */
class ParTreeView_Slider : public QSlider
{
    Q_OBJECT

public:
    explicit ParTreeView_Slider(QWidget *parent = nullptr);

    void setDefaultPosition (const int pos);

protected:
    void paintEvent (QPaintEvent *event) override;

private:
    int m_defaultPos = -1;      // Slider position of the default, -1 none
};

////////////////////////////////////////////////////////////////////////////////
// ParTreeView_Bits class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Bits of a value in the detail panel (Display as BIN): nibbles of 4 bits
 *  side by side, most significant first, each with its bit numbers and its
 *  hex digit below. Rows of nibbles wrap to the width (the height follows
 *  in resizeEvent: a layout in a scroll area ignores height for width).
 */
class ParTreeView_Bits : public QWidget
{
public:
    explicit ParTreeView_Bits(QWidget *parent = nullptr);

    void  setBits           (const quint32 bits, const int width);

    int   heightForWidth    (int w) const override;
    QSize sizeHint          (void) const override;

protected:
    void paintEvent  (QPaintEvent *event) override;
    void resizeEvent (QResizeEvent *event) override;

private:
    quint32 m_bits  = 0;
    int     m_width = 8;        // Bits shown: 8, 16 or 32

    int nibblesPerRow (const int w) const;
};

////////////////////////////////////////////////////////////////////////////////
// ParTreeView_Bytes class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Byte array value in the detail panel, in one of two views:
 *  Bytes: a hex tile per byte with its index below, 4 bytes (a 32-bit word)
 *  side by side, words wrap to the width.
 *  Bits: a row per byte, its index, hex and 8 bit cells as in Display as BIN
 *  (most significant first) and its bit range (byte n holds bits 8n+7..8n).
 *  The height follows the width in resizeEvent, as for ParTreeView_Bits.
 *
 *  While editable (RW parameter, port open) a click on a bit cell toggles
 *  that bit, a double click on a byte tile opens a field for that byte.
 *  The new array shows at once and goes to onEdit (the whole array).
 */
class ParTreeView_Bytes : public QWidget
{
public:
    explicit ParTreeView_Bytes(QWidget *parent = nullptr);

    void  setBytes          (const QByteArray &bytes, const bool bitRows, const QColor &text);
    void  setEditable       (const bool editable);

    int   heightForWidth    (int w) const override;
    QSize sizeHint          (void) const override;

    // A byte was changed by the user: the whole new array
    std::function<void(const QByteArray &bytes)> onEdit;

protected:
    bool event              (QEvent *event) override;
    bool eventFilter        (QObject *watched, QEvent *event) override;
    void paintEvent         (QPaintEvent *event) override;
    void resizeEvent        (QResizeEvent *event) override;
    void mousePressEvent    (QMouseEvent *event) override;
    void mouseDoubleClickEvent (QMouseEvent *event) override;
    void mouseMoveEvent     (QMouseEvent *event) override;

private:
    QByteArray  m_bytes;
    bool        m_bitRows  = false;
    bool        m_editable = false;
    QColor      m_text;

    // Field over a byte tile (Bytes view), m_editIndex is its byte, -1 none
    QLineEdit * m_editor    = nullptr;
    int         m_editIndex = -1;

    int   wordsPerRow   (const int w) const;
    int   byteAt        (const QPoint &pos) const;
    QRect tileRect      (const int i) const;
    bool  bitAt         (const QPoint &pos, int *byte, int *bit) const;
    void  editByte      (const int i);
    void  commitEdit    (void);
    void  closeEditor   (void);
    void  changeByte    (const int i, const quint8 value);
};

////////////////////////////////////////////////////////////////////////////////
// ParTreeView class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Shows the parameters of ParMenu as a tree (one top-level item per
 *  groupe) next to a detail panel of the selected parameter.
 *
 *  Holds copies of the parameters only for display. Every command goes
 *  through ParMenu (signals), which owns the parameters and the CLI state
 *  and reports values back with setValue().
 */
class ParTreeView : public QWidget
{
    Q_OBJECT

public:
    explicit ParTreeView(QWidget *parent = nullptr);

    void    setParameters   (const QVector<Parameter> &params, const bool onlyChanged, const bool flat);
    void    applyFilter     (const QString &text, const QSet<QString> &collapsed);
    void    setValue        (const QString &parId, const QString &value);
    void    setDisplayFormat (const QString &parId, const int format);
    QString displayText     (const QString &parId) const;
    void    flash           (const QString &parId, const QColor &color);
    void    clearFlash      (void);
    void    select          (const QString &parId);
    void    setPortOpen     (const bool open);
    void    setControlIds   (const QSet<QString> &parIds);
    void    setCollapseAllIcons (const QIcon &collapse, const QIcon &expand);
    void    focusValueField (void);
    void    watchResult     (const QString &parId, const int result);
    void    controlResult   (const QString &parId, const int result);

    // Kind of a parameter's value control
    static bool sliderScale (const Parameter &par, double *step, int *steps);

    // Unit column width that fits 6 characters (tree and table)
    static int  unitColumnMinWidth (void);

    void    saveLayout      (void);
    void    setToolbar      (QWidget *toolbar);

    const Parameter * parameter (const QString &parId) const;
    bool isPortOpen (void) const { return m_portOpen; }

    // X of parameter names of top groupe rows (from the row's left edge);
    // subgroupe rows add PARTREE_LEVEL_INDENT per level
    int  nameOffset (void) const { return m_nameOffset; }

    // The mouse is over the fold arrow of this groupe row
    bool isArrowHovered (const QModelIndex &index) const { return m_hoverArrow.isValid() && ( m_hoverArrow == index ); }

protected:
    bool eventFilter (QObject *watched, QEvent *event) override;

public:

////////////////////////////////////////////////////////////////////////////////
//  Signals
////////////////////////////////////////////////////////////////////////////////
signals:
    void selected               (const QString &parId);
    void writeRequested         (const QString &parId, const QString &value);
    void readRequested          (const QString &parId);
    void groupeToggled          (const QString &groupe, const bool collapsed);
    void collapseAllRequested   (void);
    void expandAllRequested     (void);
    void contextMenuRequested   (const QString &parId, const QPoint &globalPos);
    void controlRequested       (const QString &parId, const QRect &buttonRect);
    void watchRequested         (const QString &parId);

////////////////////////////////////////////////////////////////////////////////
//  Private Methods/Members
////////////////////////////////////////////////////////////////////////////////
private:
    QSplitter    * m_splitter       = nullptr;
    QGroupBox    * m_toolbarCard    = nullptr;     // PAR toolbar above the detail card
    QVBoxLayout  * m_toolbarLayout  = nullptr;
    QTreeWidget  * m_tree           = nullptr;
    QPushButton  * m_collapseAllBtn = nullptr;
    QPushButton  * m_expandAllBtn   = nullptr;

    // Detail panel
    QWidget      * m_detail         = nullptr;
    QLabel       * m_hint           = nullptr;
    QLabel       * m_path           = nullptr;
    QLabel       * m_name           = nullptr;
    QLabel       * m_value          = nullptr;
    QLabel       * m_unit           = nullptr;
    QLabel       * m_default        = nullptr;
    ParTreeView_Bits * m_bits       = nullptr;
    QWidget      * m_sliderBox      = nullptr;
    ParTreeView_Slider * m_slider   = nullptr;
    QLabel       * m_sliderMin      = nullptr;
    QLabel       * m_sliderMax      = nullptr;
    QWidget      * m_editRow        = nullptr;
    QLineEdit    * m_edit           = nullptr;
    QLabel       * m_editUnit       = nullptr;
    QPushButton  * m_writeBtn       = nullptr;
    QPushButton  * m_defaultBtn     = nullptr;
    QPushButton  * m_readBtn        = nullptr;
    QRegularExpressionValidator * m_validator = nullptr;
    // Why a typed string or byte array is not written (below the field)
    QLabel       * m_editError      = nullptr;
    // String or byte array value: own row, wraps over the full width
    QLabel       * m_valueLong      = nullptr;
    // Byte array value: length and Bytes/Bits switch, then the bytes
    QWidget      * m_byteBar        = nullptr;
    QLabel       * m_byteCount      = nullptr;
    QPushButton  * m_bytesBtn       = nullptr;
    QPushButton  * m_bitsBtn        = nullptr;
    ParTreeView_Bytes * m_byteView  = nullptr;
    // Byte arrays shown as Bits, by ID (Bytes is not kept); lasts for the session
    QSet<QString>  m_byteBits;
    // Parameter whose value fills the field (string, byte array), so a new
    // value of the same parameter replaces the text only when not edited
    QString        m_editFilledId;

    // Button (Write, Set to default, Read) of the request in progress: it
    // flashes green or red with the response, m_flashedBtn until m_btnTimer
    QPushButton  * m_pendingBtn     = nullptr;
    QString        m_pendingId;
    QPushButton  * m_flashedBtn     = nullptr;
    QTimer       * m_btnTimer       = nullptr;
    QLabel       * m_desc           = nullptr;
    QLabel       * m_range          = nullptr;
    QLabel       * m_rangeKey       = nullptr;     // "Range", or "Length" for a string or byte array
    QLabel       * m_type           = nullptr;
    QLabel       * m_access         = nullptr;
    QLabel       * m_persistence    = nullptr;
    QPushButton  * m_watchBtn       = nullptr;
    QPushButton  * m_controlBtn     = nullptr;

    // Keys and arrow clicks on the slider write after a pause
    QTimer       * m_sliderTimer    = nullptr;
    double         m_sliderStep     = 1.0;

    // Shown parameters by ID, in groupe order, and their items
    QHash<QString, Parameter>         m_params;
    QHash<QString, QTreeWidgetItem *> m_items;
    QHash<QString, QTreeWidgetItem *> m_groupes;
    QHash<QString, int>               m_format;         // HEX/BIN by ID, also of parameters not shown
    QSet<QString>                     m_controlIds;

    QString m_selectedId;
    int     m_nameOffset = 60;
    int     m_maxLevel   = 1;                       // Deepest groupe level shown

    // Groupe row whose fold arrow is under the mouse
    QPersistentModelIndex m_hoverArrow;
    bool    m_portOpen  = false;
    bool    m_searching = false;

    // Value column width set by the user; it widens beyond it to fit a
    // HEX/BIN text and comes back when that text goes (fitValueColumn)
    int     m_valueWidth   = 0;
    int     m_rangeWidth   = 0;       // Kept while the range column is hidden
    bool    m_fittingValue = false;

    QWidget * buildDetailPanel (void);
    void flashButton        (QPushButton *btn, const QColor &color);
    void writeTyped         (void);
    void showDetail         (void);
    void showDetailValue    (const Parameter &par, const bool changed);
    void updateGroupeCount  (QTreeWidgetItem *groupe);
    void fitValueColumn     (void);
    bool filterGroupe       (QTreeWidgetItem *groupe, const QString &text, const QSet<QString> &collapsed,
                             const bool parentMatch);
    void updateEnabled      (void);
    void itemClicked        (QTreeWidgetItem *item, const int column);
    void itemDoubleClicked  (QTreeWidgetItem *item, const int column);
    void toggleGroupe       (QTreeWidgetItem *groupe);
    void sliderMoved        (const int pos);
    void writeSlider        (void);
    double sliderValue      (const int pos) const;
};

#endif // PARTREEVIEW_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
