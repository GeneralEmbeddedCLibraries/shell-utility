// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      CliConsole.h
*@brief     Console of the CLI page: output and a prompt line, like a terminal
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup CLICONSOLE
* @{ <!-- BEGIN GROUP -->
*
*/
////////////////////////////////////////////////////////////////////////////////

#ifndef CLICONSOLE_H
#define CLICONSOLE_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QColor>
#include <QList>
#include <QPlainTextEdit>
#include <QStringList>

class QFrame;
class QLabel;
class QLineEdit;
class QTimer;

////////////////////////////////////////////////////////////////////////////////
// CliConsole class
////////////////////////////////////////////////////////////////////////////////

/**
 *  The last line (block) of the document is always the prompt with the typed
 *  text, output is inserted above it, so it never breaks up what is typed.
 *
 *  The widget is read-only for Qt: the typed text and its caret live in
 *  m_input and m_caret, and renderInput() writes them to the last line. Old
 *  output can therefore be selected and copied, but never changed. The caret
 *  is drawn here (Qt draws none in a read-only editor).
 */
class CliConsole : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit CliConsole(QWidget *parent = nullptr);

    // Piece of an output line
    struct Part
    {
        QString text;
        QColor  color;
        bool    bold;
    };

    void        appendLine   (const QList<Part> &parts);
    void        clearOutput  (void);
    QString     outputText   (void) const;      // Without the prompt line

    // Text before the typed command, e.g. "my-pc> "
    void        setPrompt    (const QString &prompt);
    QString     prompt       (void) const { return m_prompt; }

    // Commands can be typed (port open). The typed text is kept while not.
    void        setActive    (const bool active);

    void        setHistory   (const QStringList &commands);
    QStringList history      (void) const { return m_history; }
    void        addToHistory (const QString &command);

    // Command names Tab completes
    void        setCommands  (const QStringList &names);

signals:
    void commandEntered (const QString &command);   // Empty for Enter alone
    void inputDropped   (const QString &text);      // Ctrl+C
    void historyChanged (void);
    void clearedByUser  (void);                     // Ctrl+L or its menu entry

protected:
    void     keyPressEvent     (QKeyEvent *event) override;
    void     inputMethodEvent  (QInputMethodEvent *event) override;
    QVariant inputMethodQuery  (Qt::InputMethodQuery query) const override;
    void     mouseReleaseEvent (QMouseEvent *event) override;
    void     contextMenuEvent  (QContextMenuEvent *event) override;
    void     focusInEvent      (QFocusEvent *event) override;
    void     focusOutEvent     (QFocusEvent *event) override;
    void     paintEvent        (QPaintEvent *event) override;
    void     resizeEvent       (QResizeEvent *event) override;
    bool     focusNextPrevChild(bool next) override;
    bool     eventFilter       (QObject *obj, QEvent *event) override;

private:
    QString     m_prompt;
    QString     m_input;
    int         m_caret      = 0;       // In m_input
    bool        m_active     = false;

    QStringList m_history;              // Oldest first
    int         m_historyIdx = 0;       // m_history.size(): the new command
    QString     m_newInput;             // New command while the history is shown

    // Lines of a multi-line paste, each comes to the prompt after an Enter
    QStringList m_pasteQueue;

    QStringList m_commands;             // Sorted

    // Ctrl+R: search in the history, on the prompt line. The typed text stays
    // in m_input until a found command is taken.
    bool        m_searching  = false;
    QString     m_search;
    int         m_searchIdx  = -1;      // In m_history, -1: nothing found

    // Ctrl+F: search in the output, a bar over the top right corner
    QFrame    * m_findBar    = nullptr;
    QLineEdit * m_findEdit   = nullptr;
    QLabel    * m_findCount  = nullptr;
    QTimer    * m_findTimer  = nullptr; // New output while the bar is shown
    QList<int>  m_findHits;             // Positions in the document, ascending

    void renderInput    (void);
    void showCaret      (void);
    void setInput       (const QString &text, const int caret);
    void insertInput    (const QString &text);
    void enterInput     (void);
    void stepHistory    (const int step);
    void copySelection  (void);
    void pasteText      (const QString &text);
    int  wordBoundary   (const int direction) const;
    int  caretOffset    (void) const;

    void completeCommand (void);

    void startSearch    (void);
    void setSearch      (const QString &text);
    void stepSearch     (const int step);
    void endSearch      (const bool take);
    bool searchKey      (QKeyEvent *event);

    void createFindBar  (void);
    void placeFindBar   (void);
    void openFind       (void);
    void closeFind      (void);
    void updateFind     (void);
    void showFindHits   (void);
    void stepFind       (const int step);
    void selectFindHit  (const int idx);
};

#endif // CLICONSOLE_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
