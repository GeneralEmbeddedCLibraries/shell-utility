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
#include <QFrame>
#include <QHBoxLayout>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QTextBlock>
#include <QTimer>

#include <algorithm>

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

// Listed command names, background of found text
constexpr QColor CLICONSOLE_HINT_COLOR(   0x9d, 0x9d, 0x9d );
constexpr QColor CLICONSOLE_FIND_COLOR(   0x62, 0x4c, 0x14 );

// Shown instead of the prompt during the search in the history
const QString CLICONSOLE_SEARCH_PROMPT = QStringLiteral( "(history search) " );

// Find bar, in px, and how often it searches new output
#define CLICONSOLE_FIND_EDIT_W      ( 200 )
#define CLICONSOLE_FIND_COUNT_W     ( 84 )
#define CLICONSOLE_FIND_UPDATE_MS   ( 200 )

// Console font
const QFont CLICONSOLE_FONT(      "Consolas", 13, QFont::Normal, false );
const QFont CLICONSOLE_FONT_BOLD( "Consolas", 13, QFont::Bold,   false );

/**
 *  Find bar. Its keys and clicks must not reach the console below: Enter in
 *  the find field would send the typed command.
 */
class CliConsole_FindBar : public QFrame
{
public:
    explicit CliConsole_FindBar(QWidget *parent) : QFrame( parent )
    {
        setAttribute( Qt::WA_NoMousePropagation );
        setContextMenuPolicy( Qt::PreventContextMenu );
    }

protected:
    void keyPressEvent(QKeyEvent *event) override { event->accept(); }
};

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

    createFindBar();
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

    if ( m_findBar->isVisible()) updateFind();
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

    if ( !active )
    {
        m_pasteQueue.clear();
        m_searching = false;
    }
    renderInput();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the command names Tab completes
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::setCommands(const QStringList &names)
{
    m_commands = names;
    m_commands.removeDuplicates();
    m_commands.sort();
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

    // A command button during the search: the positions moved
    if ( m_searching ) setSearch( m_search );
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
    if ( m_active && m_searching )
    {
        QString hit = m_search.isEmpty() ? "type a part of a command" : "nothing found";
        if ( m_searchIdx >= 0 ) hit = m_history[m_searchIdx];

        cursor.insertText( CLICONSOLE_SEARCH_PROMPT, CliConsole_Format( CLICONSOLE_PROMPT_COLOR, true ));
        cursor.insertText( m_search + "   ",         CliConsole_Format( CLICONSOLE_CARET_COLOR,  true ));
        cursor.insertText( hit, ( m_searchIdx >= 0 ) ? CliConsole_Format( CLICONSOLE_INPUT_COLOR, true )
                                                     : CliConsole_Format( GUICOMMON_BRAND_GRAY, false ));
    }
    else if ( m_active )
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
    if ( m_active ) cursor.setPosition( cursor.position() + caretOffset());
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
    m_searching = false;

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

    if ( m_searching )
    {
        setSearch( m_search + lines.first());
        return;
    }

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
* @brief    Tab: complete the command name before the caret
*
*           The names that fit are listed when there is nothing more to add. No
*           space is added behind the name, the device would get it too.
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::completeCommand(void)
{
    const QString typed = m_input.left( m_caret );
    if ( typed.contains( ' ' )) return;

    QStringList found;
    for ( const QString &name : std::as_const( m_commands ))
    {
        if ( name.startsWith( typed )) found.append( name );
    }
    if ( found.isEmpty()) return;

    // What all of them start with
    QString common = found.first();
    for ( const QString &name : std::as_const( found ))
    {
        while ( !name.startsWith( common )) common.chop( 1 );
    }

    if ( common.size() > typed.size())
    {
        // The caret in a word: its rest is not doubled
        QString rest = m_input.mid( m_caret );
        const QString added = common.mid( typed.size());
        if ( rest.startsWith( added )) rest.remove( 0, added.size());

        setInput( common + rest, common.size());
        return;
    }
    if ( 1 == found.size()) return;

    // In columns, as wide as the console
    int width = 0;
    for ( const QString &name : std::as_const( found )) width = qMax( width, int( name.size()) + 2 );

    const int chars   = int( viewport()->width() / QFontMetricsF( CLICONSOLE_FONT ).horizontalAdvance( ' ' )) - 1;
    const int columns = qMax( 1, chars / width );

    for ( int i = 0; i < found.size(); i += columns )
    {
        QString line;
        for ( const QString &name : found.mid( i, columns )) line += name.leftJustified( width );
        appendLine({{ line.trimmed(), CLICONSOLE_HINT_COLOR, false }});
    }
    showCaret();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Ctrl+R: start the search in the history
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::startSearch(void)
{
    m_searching = true;
    setSearch( QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Search the newest command with a text in it
*
* @param[in]    text    - Searched text, empty finds nothing
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::setSearch(const QString &text)
{
    m_search    = text;
    m_searchIdx = -1;

    for ( int i = m_history.size() - 1; ( i >= 0 ) && ( m_searchIdx < 0 ) && !m_search.isEmpty(); i-- )
    {
        if ( m_history[i].contains( m_search, Qt::CaseInsensitive )) m_searchIdx = i;
    }

    renderInput();
    showCaret();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Go to the next older or newer command with the text
*
* @param[in]    step    - -1 older, 1 newer
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::stepSearch(const int step)
{
    if ( m_searchIdx < 0 ) return;

    // The same command again is no new hit
    for ( int i = m_searchIdx + step; ( i >= 0 ) && ( i < m_history.size()); i += step )
    {
        if ( !m_history[i].contains( m_search, Qt::CaseInsensitive ) || ( m_history[i] == m_history[m_searchIdx] )) continue;

        m_searchIdx = i;
        renderInput();
        break;
    }
    showCaret();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    End the search in the history
*
*           Nothing is sent: a found command goes to the prompt line.
*
* @param[in]    take    - Take the found command, else the typed text comes back
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::endSearch(const bool take)
{
    m_searching = false;

    if ( !take || ( m_searchIdx < 0 ))
    {
        setInput( m_input, m_caret );
        return;
    }

    // As if reached with Up: Down leads back to the typed text
    if ( m_historyIdx == m_history.size()) m_newInput = m_input;
    m_historyIdx = m_searchIdx;

    const QString text = m_history[m_searchIdx];
    setInput( text, text.size());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Key during the search in the history
*
* @param[in]    event   - Key event
* @return   true when the key is handled
*/
////////////////////////////////////////////////////////////////////////////////
bool CliConsole::searchKey(QKeyEvent *event)
{
    const bool ctrl = ( event->modifiers() & Qt::ControlModifier ) && !( event->modifiers() & Qt::AltModifier );

    switch ( event->key())
    {
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Tab:       endSearch( true );                                              return true;
        case Qt::Key_Escape:    endSearch( false );                                             return true;
        case Qt::Key_Up:        stepSearch( -1 );                                               return true;
        case Qt::Key_Down:      stepSearch( 1 );                                                return true;
        case Qt::Key_Backspace: setSearch( ctrl ? QString() : m_search.chopped( qMin( 1, int( m_search.size())))); return true;
        case Qt::Key_Delete:                                                                    return true;

        // The caret keys take the command and move in it
        case Qt::Key_Left:
        case Qt::Key_Right:
        case Qt::Key_Home:
        case Qt::Key_End:       endSearch( true );                                              return false;
        default:                                                                                break;
    }

    if ( !ctrl ) return false;

    if      ( Qt::Key_R == event->key()) stepSearch( -1 );
    else if ( Qt::Key_C == event->key()) endSearch( false );
    else                                 return false;

    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Create the bar of the search in the output
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::createFindBar(void)
{
    m_findBar = new CliConsole_FindBar( this );
    m_findBar->setObjectName( "cliFindBar" );
    m_findBar->hide();

    m_findEdit = new QLineEdit( m_findBar );
    m_findEdit->setPlaceholderText( "Find in console" );
    m_findEdit->setFixedWidth( CLICONSOLE_FIND_EDIT_W );
    m_findEdit->installEventFilter( this );

    m_findCount = new QLabel( m_findBar );
    m_findCount->setMinimumWidth( CLICONSOLE_FIND_COUNT_W );

    QHBoxLayout * layout = new QHBoxLayout( m_findBar );
    layout->setContentsMargins( 6, 6, 6, 6 );
    layout->setSpacing( 6 );
    layout->addWidget( m_findEdit );
    layout->addWidget( m_findCount );

    const auto addButton = [this, layout]( const QString &icon, const QString &text, const QString &tip )
    {
        QPushButton * btn = new QPushButton( text, m_findBar );
        if ( !icon.isEmpty()) btn->setIcon( QIcon( icon ));
        btn->setIconSize( QSize( 12, 12 ));
        btn->setFixedSize( 26, 26 );
        btn->setToolTip( tip );
        btn->setFocusPolicy( Qt::NoFocus );
        layout->addWidget( btn );
        return btn;
    };
    connect( addButton( ":/icons/chevron_up.png",   QString(), "Older (Enter)" ),       &QPushButton::clicked, this, [this]() { stepFind( -1 ); });
    connect( addButton( ":/icons/chevron_down.png", QString(), "Newer (Shift+Enter)" ), &QPushButton::clicked, this, [this]() { stepFind( 1 ); });
    connect( addButton( QString(), QString::fromUtf8( "\xE2\x9C\x95" ), "Close (Esc)" ), &QPushButton::clicked, this, &CliConsole::closeFind );

    // New output is searched a few times per second at most
    m_findTimer = new QTimer( this );
    m_findTimer->setSingleShot( true );
    m_findTimer->setInterval( CLICONSOLE_FIND_UPDATE_MS );
    connect( m_findTimer, &QTimer::timeout, this, &CliConsole::updateFind );
    connect( document(), &QTextDocument::contentsChanged, this, [this]()
    {
        if ( m_findBar->isVisible() && !m_findTimer->isActive()) m_findTimer->start();
    });

    // Typing starts at the newest line again
    connect( m_findEdit, &QLineEdit::textChanged, this, [this]()
    {
        updateFind();
        if ( !m_findHits.isEmpty()) selectFindHit( m_findHits.size() - 1 );
    });

    // Only the hits in view are marked
    connect( verticalScrollBar(), &QScrollBar::valueChanged, this, &CliConsole::showFindHits );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Keep the find bar in the top right corner
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::placeFindBar(void)
{
    m_findBar->adjustSize();
    m_findBar->move( qMax( 0, viewport()->geometry().right() - m_findBar->width() - 8 ), viewport()->geometry().top() + 8 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Ctrl+F: show the find bar, with the selected text
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::openFind(void)
{
    const QString selected = textCursor().selectedText();

    placeFindBar();
    m_findBar->show();
    m_findBar->raise();
    m_findEdit->setFocus();

    if ( !selected.isEmpty() && !selected.contains( QChar::ParagraphSeparator )) m_findEdit->setText( selected );
    m_findEdit->selectAll();
    updateFind();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Close the find bar, the found text stays selected
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::closeFind(void)
{
    m_findBar->hide();
    m_findTimer->stop();
    m_findHits.clear();
    setExtraSelections({});
    setFocus();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Search the output, without the prompt line
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::updateFind(void)
{
    const QString text = m_findEdit->text();

    m_findHits.clear();
    if ( !text.isEmpty())
    {
        const QTextBlock last = document()->lastBlock();
        for ( QTextBlock block = document()->begin(); block != last; block = block.next())
        {
            const QString line = block.text();
            for ( int at = line.indexOf( text, 0, Qt::CaseInsensitive ); at >= 0; at = line.indexOf( text, at + text.size(), Qt::CaseInsensitive ))
            {
                m_findHits.append( block.position() + at );
            }
        }
    }
    showFindHits();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Mark the hits in view and show the count
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::showFindHits(void)
{
    if ( !m_findBar->isVisible()) return;

    const int size = m_findEdit->text().size();
    const int from = firstVisibleBlock().position();
    const int to   = cursorForPosition( viewport()->rect().bottomRight()).position();

    QTextCharFormat format;
    format.setBackground( CLICONSOLE_FIND_COLOR );
    format.setForeground( Qt::white );              // Readable also on red lines

    QList<QTextEdit::ExtraSelection> marks;
    for ( auto hit = std::lower_bound( m_findHits.cbegin(), m_findHits.cend(), from ); ( hit != m_findHits.cend()) && ( *hit <= to ); ++hit )
    {
        // Lines may be gone since the last search
        if ( *hit + size >= document()->characterCount()) break;

        QTextCursor cursor( document());
        cursor.setPosition( *hit );
        cursor.setPosition( *hit + size, QTextCursor::KeepAnchor );
        marks.append({ cursor, format });
    }
    setExtraSelections( marks );

    // The current hit is the selected text
    const int  current = m_findHits.indexOf( textCursor().selectionStart());
    const bool shown   = ( current >= 0 ) && ( textCursor().selectionEnd() - textCursor().selectionStart() == size );

    if      ( 0 == size )           m_findCount->clear();
    else if ( m_findHits.isEmpty()) m_findCount->setText( "No results" );
    else if ( shown )               m_findCount->setText( QString( "%1 of %2" ).arg( current + 1 ).arg( m_findHits.size()));
    else                            m_findCount->setText( QString( "%1 found" ).arg( m_findHits.size()));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Go to the next older or newer hit, after the last one to the first
*
* @param[in]    step    - -1 older (up), 1 newer (down)
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::stepFind(const int step)
{
    updateFind();
    if ( m_findHits.isEmpty()) return;

    // From the selected text, without one from the end
    const int  count = m_findHits.size();
    const int  pos   = textCursor().hasSelection() ? textCursor().selectionStart() : document()->lastBlock().position();
    const auto here  = std::lower_bound( m_findHits.cbegin(), m_findHits.cend(), pos );
    int        idx   = int( here - m_findHits.cbegin());

    if      ( step < 0 )                              idx--;
    else if (( idx < count ) && ( *here == pos ))     idx++;

    selectFindHit(( idx + count ) % count );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Select a hit and bring it in view
*
* @param[in]    idx     - Index in m_findHits
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::selectFindHit(const int idx)
{
    QTextCursor cursor( document());
    cursor.setPosition( m_findHits[idx] );
    cursor.setPosition( m_findHits[idx] + m_findEdit->text().size(), QTextCursor::KeepAnchor );
    setTextCursor( cursor );

    // Not at the edge and not under the bar
    const QRect rect = cursorRect();
    const QRect bar  = m_findBar->geometry().translated( -viewport()->pos());
    if ( !viewport()->rect().contains( rect ) || ( rect.top() < bar.bottom())) centerCursor();

    showFindHits();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Keys of the find field
*
* @param[in]    obj     - Watched object
* @param[in]    event   - Event
* @return   true when the event is handled
*/
////////////////////////////////////////////////////////////////////////////////
bool CliConsole::eventFilter(QObject *obj, QEvent *event)
{
    if (( obj == m_findEdit ) && ( QEvent::KeyPress == event->type()))
    {
        const QKeyEvent * key   = static_cast<QKeyEvent*>( event );
        const bool        shift = key->modifiers() & Qt::ShiftModifier;

        switch ( key->key())
        {
            case Qt::Key_Return:
            case Qt::Key_Enter:
            case Qt::Key_F3:        stepFind( shift ? 1 : -1 );     return true;
            case Qt::Key_Up:        stepFind( -1 );                 return true;
            case Qt::Key_Down:      stepFind( 1 );                  return true;
            case Qt::Key_Escape:    closeFind();                    return true;
            default:                                                break;
        }
    }
    return QPlainTextEdit::eventFilter( obj, event );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Size changed: the find bar stays in its corner
*
* @param[in]    event   - Resize event
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void CliConsole::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent( event );

    if ( m_findBar->isVisible())
    {
        placeFindBar();
        showFindHits();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Tab completes commands, Shift+Tab still leaves the console
*
* @param[in]    next    - Tab, else Shift+Tab
* @return   true when the focus moved
*/
////////////////////////////////////////////////////////////////////////////////
bool CliConsole::focusNextPrevChild(bool next)
{
    // The find field asks here too, its Tab is not for the console
    if ( next && m_active && !m_findEdit->hasFocus()) return false;

    return QPlainTextEdit::focusNextPrevChild( next );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Position of the caret in the last line
*
* @return   Position
*/
////////////////////////////////////////////////////////////////////////////////
int CliConsole::caretOffset(void) const
{
    return m_searching ? int( CLICONSOLE_SEARCH_PROMPT.size() + m_search.size())
                       : int( m_prompt.size()) + m_caret;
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
    if ( ctrl && ( Qt::Key_L == key ))              { clearOutput(); emit clearedByUser(); return; }
    if ( ctrl && ( Qt::Key_F == key ))              { openFind();    return; }
    if (( Qt::Key_Escape == key ) && m_findBar->isVisible()) { closeFind(); return; }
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
    if ( m_searching && searchKey( event )) return;
    if ( ctrl && ( Qt::Key_R == key ))
    {
        startSearch();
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
        case Qt::Key_Tab:       completeCommand();                                              return;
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

    if ( !typed || text.isEmpty() || !( text[0].isPrint() || text[0].isSurrogate()))
    {
        event->ignore();
        return;
    }

    if ( m_searching ) setSearch( m_search + text );
    else               insertInput( text );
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
    const QString text = event->commitString();

    if      ( !m_active || text.isEmpty()) {}
    else if ( m_searching )                setSearch( m_search + text );
    else                                   insertInput( text );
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

    if (( Qt::LeftButton == event->button()) && !m_searching && !textCursor().hasSelection())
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
    QAction * findAct    = menu.addAction( "Find...\tCtrl+F" );
    QAction * historyAct = menu.addAction( "Search history\tCtrl+R" );
    menu.addSeparator();
    QAction * clearAct = menu.addAction( "Clear console\tCtrl+L" );

    copyAct->setEnabled( textCursor().hasSelection());
    pasteAct->setEnabled( m_active && !QApplication::clipboard()->text().isEmpty());

    historyAct->setEnabled( m_active );

    const QAction * chosen = menu.exec( event->globalPos());

    if      ( nullptr  == chosen ) return;
    else if ( copyAct  == chosen ) copySelection();
    else if ( pasteAct == chosen ) pasteText( QApplication::clipboard()->text());
    else if ( allAct   == chosen ) selectAll();
    else if ( findAct  == chosen ) openFind();
    else if ( historyAct == chosen ) startSearch();
    else if ( clearAct == chosen )
    {
        clearOutput();
        emit clearedByUser();
    }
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
    const QString under = cursor.block().text().mid( caretOffset(), 1 ).leftJustified( 1 );
    cursor.setPosition( cursor.position() + caretOffset());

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
