// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      CliConsole.cpp
*@brief     Console of the CLI page: output and a prompt line, like a terminal
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup CLICONSOLE
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "CliConsole.h"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>

#include "GuiCommon.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// The console keeps at most this many lines
#define CLICONSOLE_MAX_LINES        ( 20000 )

// Commands kept in the history
#define CLICONSOLE_HISTORY_DEPTH    ( 200 )

// Prompt (green as in the Ubuntu terminal), typed command, caret
constexpr QColor CLICONSOLE_PROMPT_COLOR( 0x53, 0xc6, 0x53 );
constexpr QColor CLICONSOLE_INPUT_COLOR(  0x62, 0xb6, 0xd9 );
constexpr QColor CLICONSOLE_CARET_COLOR(  0xcc, 0xcc, 0xcc );
constexpr QColor CLICONSOLE_CARET_TEXT(   0x1e, 0x1e, 0x1e );

// Console font
const QFont CLICONSOLE_FONT(      "Consolas", 13, QFont::Normal, false );
const QFont CLICONSOLE_FONT_BOLD( "Consolas", 13, QFont::Bold,   false );

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Format of console text
*
* @param[in]    color   - Text colour
* @param[in]    bold    - Bold font
* @return   Format
*/
////////////////////////////////////////////////////////////////////////////////
static QTextCharFormat CliConsole_Format(const QColor &color, const bool bold)
{
    QTextCharFormat format;
    format.setForeground( color );
    format.setFont( bold ? CLICONSOLE_FONT_BOLD : CLICONSOLE_FONT );
    return format;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Constructor
*
* @param[in]    parent  - Parent widget
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
CliConsole::CliConsole(QWidget *parent)
    : QPlainTextEdit( parent )
{
    setReadOnly( true );
    setTextInteractionFlags( Qt::TextSelectableByMouse );
    setFocusPolicy( Qt::StrongFocus );

    // Characters composed from several keys (dead keys, input methods)
    setAttribute( Qt::WA_InputMethodEnabled );

    // Bounded: the oldest lines drop out, so long sessions stay fast. This
    // also turns off undo, which must not touch the output.
    setMaximumBlockCount( CLICONSOLE_MAX_LINES + 1 );

    renderInput();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Print a line above the prompt
*
*           The view follows only when it was at the end, so reading or selecting
*           older output is not interrupted.
*
* @param[in]    parts   - Text of the line, in pieces of one format
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::appendLine(const QList<Part> &parts)
{
    QScrollBar * bar    = verticalScrollBar();
    const bool   follow = ( bar->value() == bar->maximum());

    // Own cursor, the user's selection is not touched
    QTextCursor cursor( document()->lastBlock());
    cursor.beginEditBlock();
    for ( const Part &part : parts )
    {
        cursor.insertText( part.text, CliConsole_Format( part.color, part.bold ));
    }
    cursor.insertText( "\n", CliConsole_Format( CLICONSOLE_CARET_COLOR, false ));
    cursor.endEditBlock();

    if ( follow ) bar->setValue( bar->maximum());

    // The caret moved with the prompt line
    viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Remove all output, the prompt line with the typed text stays
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::clearOutput(void)
{
    clear();
    renderInput();
    showCaret();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    All output lines, without the prompt line
*
* @return   Text
*/
////////////////////////////////////////////////////////////////////////////////
QString CliConsole::outputText(void) const
{
    const QString text = toPlainText();
    const int     end  = text.lastIndexOf( '\n' );

    return ( end < 0 ) ? QString() : text.left( end + 1 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the prompt
*
* @param[in]    prompt  - Text before the typed command, with its space
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::setPrompt(const QString &prompt)
{
    m_prompt = prompt;
    renderInput();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Allow typing (port open) or not
*
* @param[in]    active  - true when commands can be sent
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::setActive(const bool active)
{
    m_active = active;

    if ( !active ) m_pasteQueue.clear();
    renderInput();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the commands of the last session
*
* @param[in]    commands    - Oldest first
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::setHistory(const QStringList &commands)
{
    m_history    = commands.mid( qMax( 0, commands.size() - CLICONSOLE_HISTORY_DEPTH ));
    m_historyIdx = m_history.size();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Add a sent command to the history, unless it repeats the last one
*
* @param[in]    command - Command
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::addToHistory(const QString &command)
{
    if ( !command.isEmpty() && ( m_history.isEmpty() || ( m_history.last() != command )))
    {
        m_history.append( command );
        if ( m_history.size() > CLICONSOLE_HISTORY_DEPTH ) m_history.removeFirst();

        emit historyChanged();
    }
    m_historyIdx = m_history.size();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Write the prompt and the typed text to the last line
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::renderInput(void)
{
    QScrollBar * bar    = verticalScrollBar();
    const bool   follow = ( bar->value() == bar->maximum());

    QTextCursor cursor( document()->lastBlock());
    cursor.beginEditBlock();
    cursor.movePosition( QTextCursor::EndOfBlock, QTextCursor::KeepAnchor );
    cursor.removeSelectedText();
    if ( m_active )
    {
        cursor.insertText( m_prompt, CliConsole_Format( CLICONSOLE_PROMPT_COLOR, true ));
        cursor.insertText( m_input,  CliConsole_Format( CLICONSOLE_INPUT_COLOR,  true ));
        if ( !m_pasteQueue.isEmpty())
        {
            cursor.insertText( QString( "   +%1 pasted, Enter for the next" ).arg( m_pasteQueue.size()),
                               CliConsole_Format( GUICOMMON_BRAND_GRAY, false ));
        }
    }
    else
    {
        cursor.insertText( m_prompt + "not connected", CliConsole_Format( GUICOMMON_BRAND_GRAY, false ));
    }
    cursor.endEditBlock();

    if ( follow ) bar->setValue( bar->maximum());
    viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Scroll to the caret after a key, a selection is dropped
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::showCaret(void)
{
    QTextCursor cursor( document()->lastBlock());
    if ( m_active ) cursor.setPosition( cursor.position() + m_prompt.size() + m_caret );
    setTextCursor( cursor );

    verticalScrollBar()->setValue( verticalScrollBar()->maximum());
    viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Replace the typed text
*
* @param[in]    text    - New text
* @param[in]    caret   - Caret position in it
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::setInput(const QString &text, const int caret)
{
    m_input = text;
    m_caret = qBound( 0, caret, int( m_input.size()));
    renderInput();
    showCaret();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Insert text at the caret
*
* @param[in]    text    - Text without line ends
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::insertInput(const QString &text)
{
    setInput( m_input.left( m_caret ) + text + m_input.mid( m_caret ), m_caret + text.size());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Enter: hand over the typed command, the next pasted line or an empty
*           prompt follows. The only place that sends typed text.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::enterInput(void)
{
    const QString command = m_input;
    const QString next    = m_pasteQueue.isEmpty() ? QString() : m_pasteQueue.takeFirst();

    setInput( next, next.size());
    m_newInput.clear();
    addToHistory( command );
    emit commandEntered( command );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Up and Down: show an older or newer command
*
*           After the newest one comes the text typed before.
*
* @param[in]    step    - -1 older, 1 newer
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::stepHistory(const int step)
{
    const int idx = qBound( 0, m_historyIdx + step, int( m_history.size()));
    if ( idx == m_historyIdx )
    {
        showCaret();
        return;
    }

    if ( m_historyIdx == m_history.size()) m_newInput = m_input;
    m_historyIdx = idx;

    const QString text = ( idx == m_history.size()) ? m_newInput : m_history[idx];
    setInput( text, text.size());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Copy the selected text and drop the selection
*
*           Without the selection the next Ctrl+C drops the typed text.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::copySelection(void)
{
    copy();

    QTextCursor cursor = textCursor();
    cursor.clearSelection();
    setTextCursor( cursor );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Paste text at the caret, nothing is sent
*
* @param[in]    text    - Pasted text
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::pasteText(const QString &text)
{
    if ( !m_active ) return;

    QStringList lines;
    for ( QString line : QString( text ).replace( '\r', '\n' ).split( '\n' ))
    {
        line.replace( '\t', ' ' );
        line.removeIf( []( const QChar ch ) { return ch.unicode() < 0x20; });
        if ( !line.trimmed().isEmpty()) lines.append( line );
    }
    if ( lines.isEmpty()) return;

    if ( 1 == lines.size())
    {
        insertInput( lines.first());
        return;
    }

    // The text is split at the caret, as in an editor. Only Enter sends: the
    // first line goes to the prompt, each Enter brings the next one.
    lines.last() += m_input.mid( m_caret );
    const QString first = m_input.left( m_caret ) + lines.takeFirst();

    m_pasteQueue = lines + m_pasteQueue;
    setInput( first, first.size());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Caret position one word to the left or right
*
* @param[in]    direction   - -1 left, 1 right
* @return   Position in the typed text
*/
////////////////////////////////////////////////////////////////////////////////
int CliConsole::wordBoundary(const int direction) const
{
    const auto word = [this]( const int idx ) { return m_input[idx].isLetterOrNumber() || ( '_' == m_input[idx] ); };
    int        pos  = m_caret;

    if ( direction < 0 )
    {
        while (( pos > 0 ) && !word( pos - 1 )) pos--;
        while (( pos > 0 ) &&  word( pos - 1 )) pos--;
    }
    else
    {
        while (( pos < m_input.size()) &&  word( pos )) pos++;
        while (( pos < m_input.size()) && !word( pos )) pos++;
    }
    return pos;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Keys: typing and editing go to the prompt line wherever the user clicked
*
* @param[in]    event   - Key event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::keyPressEvent(QKeyEvent *event)
{
    const Qt::KeyboardModifiers mods = event->modifiers() & ( Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier );
    const int  key       = event->key();
    const bool ctrl      = ( mods == Qt::ControlModifier );
    const bool ctrlShift = ( mods == ( Qt::ControlModifier | Qt::ShiftModifier ));
    const bool selected  = textCursor().hasSelection();

    event->accept();

    // ---- Also without a device ----
    if (( event->matches( QKeySequence::Copy ) || ( ctrlShift && ( Qt::Key_C == key ))) && selected )
    {
        copySelection();
        return;
    }
    if ( event->matches( QKeySequence::SelectAll )) { selectAll();   return; }
    if ( ctrl && ( Qt::Key_L == key ))              { clearOutput(); return; }
    if (( Qt::Key_PageUp == key ) || ( Qt::Key_PageDown == key ))
    {
        verticalScrollBar()->triggerAction(( Qt::Key_PageUp == key ) ? QAbstractSlider::SliderPageStepSub
                                                                     : QAbstractSlider::SliderPageStepAdd );
        return;
    }

    if ( !m_active )
    {
        event->ignore();
        return;
    }

    // ---- Prompt line ----
    if ( event->matches( QKeySequence::Paste ) || ( ctrlShift && ( Qt::Key_V == key )))
    {
        pasteText( QApplication::clipboard()->text());
        return;
    }
    if ( ctrl && ( Qt::Key_C == key ))
    {
        const QString text = m_input;
        m_pasteQueue.clear();
        m_historyIdx = m_history.size();
        setInput( QString(), 0 );
        if ( !text.isEmpty()) emit inputDropped( text );
        return;
    }

    switch ( key )
    {
        case Qt::Key_Return:
        case Qt::Key_Enter:     enterInput();                                                   return;
        case Qt::Key_Up:        stepHistory( -1 );                                              return;
        case Qt::Key_Down:      stepHistory( 1 );                                               return;
        case Qt::Key_Left:      setInput( m_input, ctrl ? wordBoundary( -1 ) : m_caret - 1 );   return;
        case Qt::Key_Right:     setInput( m_input, ctrl ? wordBoundary( 1 )  : m_caret + 1 );   return;
        case Qt::Key_Home:      setInput( m_input, 0 );                                         return;
        case Qt::Key_End:       setInput( m_input, m_input.size());                             return;
        case Qt::Key_Escape:    m_pasteQueue.clear(); setInput( QString(), 0 );                 return;

        case Qt::Key_Backspace:
        {
            const int from = ctrl ? wordBoundary( -1 ) : qMax( 0, m_caret - 1 );
            setInput( m_input.left( from ) + m_input.mid( m_caret ), from );
            return;
        }
        case Qt::Key_Delete:
        {
            const int to = ctrl ? wordBoundary( 1 ) : m_caret + 1;
            setInput( m_input.left( m_caret ) + m_input.mid( to ), m_caret );
            return;
        }
        default:
            break;
    }

    // Text; AltGr characters come with Ctrl and Alt on Windows
    const QString text = event->text();
    const bool    typed = ( mods == Qt::NoModifier ) || ( mods == Qt::ShiftModifier )
                       || (( mods & Qt::ControlModifier ) && ( mods & Qt::AltModifier ));

    if ( typed && !text.isEmpty() && ( text[0].isPrint() || text[0].isSurrogate())) insertInput( text );
    else                                                                            event->ignore();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Text composed from several keys, e.g. a dead key and a letter
*
* @param[in]    event   - Input method event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::inputMethodEvent(QInputMethodEvent *event)
{
    if ( m_active && !event->commitString().isEmpty()) insertInput( event->commitString());
    event->accept();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Input methods: on while commands can be typed, their window at the caret
*
* @param[in]    query   - What is asked
* @return   Answer
*/
////////////////////////////////////////////////////////////////////////////////
QVariant CliConsole::inputMethodQuery(Qt::InputMethodQuery query) const
{
    if ( Qt::ImEnabled == query ) return m_active;

    return QPlainTextEdit::inputMethodQuery( query );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Click on the typed text moves the caret, middle button pastes (Linux)
*
* @param[in]    event   - Mouse event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::mouseReleaseEvent(QMouseEvent *event)
{
    QPlainTextEdit::mouseReleaseEvent( event );
    if ( !m_active ) return;

    if (( Qt::MiddleButton == event->button()) && QApplication::clipboard()->supportsSelection())
    {
        pasteText( QApplication::clipboard()->text( QClipboard::Selection ));
        return;
    }

    if (( Qt::LeftButton == event->button()) && !textCursor().hasSelection())
    {
        const QTextBlock  last = document()->lastBlock();
        const QTextCursor hit  = cursorForPosition( event->position().toPoint());
        if ( hit.block() != last ) return;

        m_caret = qBound( 0, int( hit.position() - last.position() - m_prompt.size()), int( m_input.size()));
        viewport()->update();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Right-click menu
*
* @param[in]    event   - Context menu event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu     menu( this );
    QAction * copyAct  = menu.addAction( "Copy" );
    QAction * pasteAct = menu.addAction( "Paste" );
    QAction * allAct   = menu.addAction( "Select all" );
    menu.addSeparator();
    QAction * clearAct = menu.addAction( "Clear console" );

    copyAct->setEnabled( textCursor().hasSelection());
    pasteAct->setEnabled( m_active && !QApplication::clipboard()->text().isEmpty());

    const QAction * chosen = menu.exec( event->globalPos());

    if      ( nullptr  == chosen ) return;
    else if ( copyAct  == chosen ) copySelection();
    else if ( pasteAct == chosen ) pasteText( QApplication::clipboard()->text());
    else if ( allAct   == chosen ) selectAll();
    else if ( clearAct == chosen ) clearOutput();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Focus gained: the caret is filled
*
* @param[in]    event   - Focus event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::focusInEvent(QFocusEvent *event)
{
    QPlainTextEdit::focusInEvent( event );
    viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Focus lost: the caret is an outline
*
* @param[in]    event   - Focus event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::focusOutEvent(QFocusEvent *event)
{
    QPlainTextEdit::focusOutEvent( event );
    viewport()->update();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Text and the caret, a block as in a terminal
*
* @param[in]    event   - Paint event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::paintEvent(QPaintEvent *event)
{
    QPlainTextEdit::paintEvent( event );
    if ( !m_active ) return;

    QTextCursor cursor( document()->lastBlock());
    cursor.setPosition( cursor.position() + m_prompt.size() + m_caret );

    const QString under = ( m_caret < m_input.size()) ? QString( m_input[m_caret] ) : QString( ' ' );
    QRectF        rect  = cursorRect( cursor );
    rect.setWidth( QFontMetricsF( CLICONSOLE_FONT_BOLD ).horizontalAdvance( under ));

    QPainter p( viewport());
    if ( hasFocus())
    {
        p.fillRect( rect, CLICONSOLE_CARET_COLOR );
        p.setFont( CLICONSOLE_FONT_BOLD );
        p.setPen( CLICONSOLE_CARET_TEXT );
        p.drawText( rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, under );
    }
    else
    {
        p.setPen( CLICONSOLE_CARET_COLOR );
        p.drawRect( rect.adjusted( 0, 0, -1, -1 ));
    }
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
