// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      DeviceInterface.cpp
*@brief     CLI commands a device must answer, per page of the tool
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup DEVICEINTERFACE
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "DeviceInterface.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QAbstractTextDocumentLayout>
#include <QTextDocument>

#include "GuiCommon.h"

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// General Embedded C Libraries on GitHub
#define DEVICEINTERFACE_ORG_URL         "https://github.com/GeneralEmbeddedCLibraries"
#define DEVICEINTERFACE_CLI_URL         DEVICEINTERFACE_ORG_URL "/cli"
#define DEVICEINTERFACE_PAR_URL         DEVICEINTERFACE_ORG_URL "/parameters"

// Font of commands and answer formats
#define DEVICEINTERFACE_CODE_FONT       "Consolas"

// PDF: resolution and colours for paper (Gray text, accent headings)
#define DEVICEINTERFACE_PDF_DPI         ( 300 )
#define DEVICEINTERFACE_PDF_TEXT        "#2b2b2b"
#define DEVICEINTERFACE_PDF_DIM         "#6a6a6c"
#define DEVICEINTERFACE_PDF_ACCENT        "#297aa0"
#define DEVICEINTERFACE_PDF_CODE        "#1f4150"
#define DEVICEINTERFACE_PDF_HEADER      "#6a6a6c"
#define DEVICEINTERFACE_PDF_BOX         "#e7e7e7"
#define DEVICEINTERFACE_PDF_ROW_EVEN    "#ffffff"
#define DEVICEINTERFACE_PDF_ROW_ODD     "#f5f5f5"

////////////////////////////////////////////////////////////////////////////////
// Variables
////////////////////////////////////////////////////////////////////////////////

/**
 *  Rules for every command
 *
 *  Sources: SerialWorker::transmit, ComMenu::ComPortTransmit,
 *  CommonIsReceivedNewLineStream.
 */
static const QStringList gs_general_rules =
{
    "The tool sends a command as one text line ending in `\\r\\n` "
    "(the default, set on the Settings page for both directions). Arguments "
    "follow the name after a space and are separated by commas.",

    "The device answers with lines ending in `\\r\\n`. An answer starts with "
    "`OK`, `WAR` or `ERR`, unless the command below says otherwise. The tool "
    "waits for it before it sends the next command of the same page.",

    "A line of only numbers or `nan` separated by commas is a plot sample. "
    "Every other line is an answer, so an answer must never be numbers only.",

};

/**
 *  How the CLI module must be set up for the tool
 *
 *  Source: CLI module README and cli_cfg.h.
 */
static const QStringList gs_cli_module_setup =
{
    "Set `CLI_CFG_PAR_USE_EN` to `1` in `cli_cfg.h` and add the Device Parameters "
    "module for the `par_*` and `watch_*` commands.",

    "`watch_save` also needs `CLI_CFG_STREAM_NVM_EN` set to `1` and the NVM module.",

    "`sw_ver` and `hw_ver` answer `OK, ` followed by `CLI_CFG_INTRO_SW_VER` and "
    "`CLI_CFG_INTRO_HW_VER`. Those strings must start with `Software Version a.b.c.d` "
    "and `Hardware Version a.b.c.d`.",

    "Register the Application commands in a user command table "
    "(`cli_register_cmd_table`).",
};

/**
 *  Commands grouped by page
 *
 *  Sources: ParMenu::newLineReceived, PlotMenu::newLineReceived,
 *  CliMenu (buttons).
 */
static const QVector<DeviceInterfaceArea> gs_areas =
{
    {
        "PAR and CTRL", "Parameters page and control cards",
        {
            { "par_info", "",
              "Header line `;ID,Name,Value,Def,Min,Max,Unit,Type,Access,"
              "Persistance,Description`, then group lines and parameter rows, "
              "then `;END`. `ERR` ends the read with an error",
              "Read all: the parameter list",
              true, true },

            { "par_get", "id",
              "`OK,PAR_GET=value`, or `ERR, ...`. The value is everything "
              "after the first `=`: a number, a string in double quotes "
              "(`OK,PAR_GET=\"text\"`) or a byte array as hex "
              "(`OK,PAR_GET=0A1B2C`; empty: `OK,PAR_GET=`)",
              "Read one value, CTRL cards",
              true, true },

            { "par_set", "id,value",
              "`OK,PAR_SET=value` with the value as set (in the form of "
              "`par_get`), `WAR, ...` when it was limited, or `ERR, ...` "
              "(`ERR, Trying to set invalid parameter value!` for a wrong "
              "length or a control character, `ERR, Parameter is read only!`)",
              "Write, Set to default, CSV import, CTRL cards. The value is "
              "everything after the first comma: a number, a string in double "
              "quotes with `\"` doubled, or a byte array as upper-case hex "
              "without spaces (empty: `par_set id,`). The whole line, `\\r\\n` "
              "included, is at most 1022 bytes",
              true, true },

            { "par_save", "",
              "`OK, ...` or `ERR, ...`",
              "Store all (parameters to NVM)",
              false, true },
        },
        {
            "A parameter row has 11 comma-separated fields: ID, Name, Value, "
            "Default, Min, Max, Unit, Type, Access, Persistance, Description. "
            "The row is split on commas outside double quotes; only Value and "
            "Default of a string are quoted. Rows with another field count are "
            "skipped, so names and descriptions must not contain commas. A row "
            "is at most 2048 bytes.",

            "Type: `0` u8, `1` u16, `2` u32, `3` i8, `4` i16, `5` i32, `6` "
            "float, `7` string, `8` byte array. Access: `0` read-only, `1` "
            "read-write. Persistance: `0` or `1`. Another type is shown "
            "read-only as sent.",

            "String (`7`): Value and Default in double quotes, a `\"` in the "
            "text doubled (`\"Pump \"\"A\"\", left\"`), empty `\"\"`. Bytes "
            "0x20 to 0x7E and 0x80 to 0xFF (device font codes, one character "
            "per byte, not UTF-8), no control characters. Min and Max are the "
            "length in characters, at most 254. Unit is empty.",

            "Byte array (`8`): Value and Default as upper-case hex, two digits "
            "per byte, no separators, not quoted; empty field for an empty "
            "array. Min and Max are the length in bytes, at most 254. Unit is "
            "empty.",

            "Strings are sent and read as Latin-1, not UTF-8 "
            "(`par_set`, and lines that are not valid UTF-8).",

            "A group line starts with `:` and names the whole path, up to 3 "
            "levels: `:Motor`, `:Motor:Limits`. `: ` is the root. Rows "
            "belong to the last group line above them.",

            "Answers carry no parameter ID. The tool sends one command at a time "
            "and takes the next `OK`, `WAR` or `ERR` line as its answer.",
        },
    },

    {
        "PLOT", "Live watch and recording",
        {
            { "watch_channel", "id1,id2,...",
              "One line, `ERR, ...` on an unknown ID",
              "Set the plotted parameters, in this order",
              true, true },

            { "watch_rate", "ms",
              "`OK, ...` or `ERR, ...`",
              "Sample period, 10 to 60000 ms in steps of 10",
              true, true },

            { "watch_start", "",
              "`OK, ...`, then one sample line every period",
              "Run",
              true, true },

            { "watch_stop", "",
              "`OK, ...`",
              "Stop",
              true, true },

            { "watch_info", "",
              "`OK, period,active,count,id1,id2,...` (period in ms, active `0` "
              "or `1`, then exactly count IDs)",
              "Read watch: channels, rate and running state",
              false, true },

            { "watch_save", "",
              "`OK, ...` or `ERR, ...`",
              "Save watch (to NVM)",
              false, true },
        },
        {
            "A sample line holds one value per channel, in `watch_channel` "
            "order, separated by commas, with `nan` for no value and nothing "
            "else on the line: `21.5,0,nan`. Lines with another value count are "
            "dropped.",
        },
    },

    {
        "CLI", "Command Line Interface page buttons",
        {
            { "help", "",
              "Any text, shown as it is. Tab offers the commands of lines with a name, at least two spaces and a description.",
              "Help button",
              false, true },

            { "reset", "",
              "Any text, then the device restarts",
              "Reset button",
              false, true },
        },
        {},
    },
};

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Rules for every command
*
* @return   Rules, Markdown text
*/
////////////////////////////////////////////////////////////////////////////////
const QStringList & DeviceInterface::generalRules(void)
{
    return gs_general_rules;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Commands grouped by page
*
* @return   Pages with their commands
*/
////////////////////////////////////////////////////////////////////////////////
const QVector<DeviceInterfaceArea> & DeviceInterface::areas(void)
{
    return gs_areas;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Rich text of a description text: HTML escaped, `code` spans in
*           the code font
*
* @param[in]    text    - Text with Markdown backticks
* @return   Rich text
*/
////////////////////////////////////////////////////////////////////////////////
static QString DeviceInterface_RichText(const QString &text)
{
    static const QRegularExpression code( "`([^`]*)`" );

    QString html = text.toHtmlEscaped();
    html.replace( code, QString( "<span style=\"font-family:'%1'; color:%2;\">\\1</span>" )
                        .arg( DEVICEINTERFACE_CODE_FONT, DEVICEINTERFACE_PDF_CODE ));
    return html;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bulleted list as rich text
*
* @param[in]    items   - Texts with Markdown backticks
* @return   Rich text
*/
////////////////////////////////////////////////////////////////////////////////
static QString DeviceInterface_List(const QStringList &items)
{
    QString html = "<ul>";

    for ( const QString &item : items )
        html += "<li style=\"margin-bottom:4px;\">" + DeviceInterface_RichText( item ) + "</li>";

    return html + "</ul>";
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Link as rich text
*
* @param[in]    url     - Address, also the shown text without "https://"
* @return   Rich text
*/
////////////////////////////////////////////////////////////////////////////////
static QString DeviceInterface_Link(const QString &url)
{
    return QString( "<a href=\"%1\" style=\"color:%2;\">%3</a>" )
           .arg( url, DEVICEINTERFACE_PDF_ACCENT, QString( url ).remove( "https://" ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Whole description as an HTML document for print
*
*           Light colours for paper: Gray text, accent headings.
*
* @param[in]    appVersion  - Tool version written in the heading
* @return   HTML text
*/
////////////////////////////////////////////////////////////////////////////////
QString DeviceInterface::toHtml(const QString &appVersion)
{
    const QString code = QString( "<span style=\"font-family:'%1';\">%2</span>" ).arg( DEVICEINTERFACE_CODE_FONT );

    QString html = QString( "<html><body style=\"font-family:'%1'; font-size:9pt; color:%2;\">" )
                   .arg( GUICOMMON_FONT_FAMILY, DEVICEINTERFACE_PDF_TEXT );

    // Heading
    html += QString( "<p style=\"font-size:20pt; font-weight:bold; color:%1; margin-bottom:0px;\">"
                     "Shell utility device API</p>" ).arg( DEVICEINTERFACE_PDF_ACCENT );
    html += QString( "<p style=\"color:%1; margin-top:2px;\">CLI commands a device must answer so each page "
                     "of Shell utility V%2 works. Generated on %3.</p>" )
            .arg( DEVICEINTERFACE_PDF_DIM, appVersion, QDate::currentDate().toString( "dd.MM.yyyy" ));

    // CLI module: where most of the commands come from
    html += QString( "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"10\" style=\"margin-top:8px;\">"
                     "<tr><td bgcolor=\"%1\">" ).arg( DEVICEINTERFACE_PDF_BOX );
    html += QString( "<p style=\"font-size:12pt; font-weight:bold; color:%1; margin:0px;\">"
                     "Built on the General Embedded C Libraries CLI module</p>" ).arg( DEVICEINTERFACE_PDF_ACCENT );
    html += "<p>The commands marked <b>CLI module</b> come with the open-source CLI module of the "
            "General Embedded C Libraries, a console interpreter for embedded C that runs over any "
            "ASCII channel. Its built-in command table serves the Parameters, Control and Plot "
            "pages, the debug channels and the CLI page of Shell utility, so a device that "
            "uses it needs no code of its own for them. Only the commands marked <b>Application</b> "
            "are written in the firmware itself.</p>";
    html += "<p style=\"margin-bottom:0px;\">CLI module: " + DeviceInterface_Link( DEVICEINTERFACE_CLI_URL ) + "<br>"
            "Device Parameters (for " + code.arg( "par_*" ) + " and " + code.arg( "watch_*" ) + "): "
            + DeviceInterface_Link( DEVICEINTERFACE_PAR_URL ) + "<br>"
            "All libraries: " + DeviceInterface_Link( DEVICEINTERFACE_ORG_URL ) + "</p>";
    html += DeviceInterface_List( gs_cli_module_setup );
    html += "</td></tr></table>";

    // Rules for every command
    html += QString( "<p style=\"font-size:13pt; font-weight:bold; color:%1; margin-top:14px;\">Every command</p>" )
            .arg( DEVICEINTERFACE_PDF_ACCENT );
    html += DeviceInterface_List( gs_general_rules );

    // One section per area
    for ( const DeviceInterfaceArea &area : gs_areas )
    {
        html += QString( "<p style=\"font-size:13pt; font-weight:bold; color:%1; margin-top:14px; margin-bottom:0px;\">%2</p>"
                         "<p style=\"color:%3; margin-top:2px;\">%4</p>" )
                .arg( DEVICEINTERFACE_PDF_ACCENT, area.title.toHtmlEscaped(),
                      DEVICEINTERFACE_PDF_DIM, area.subtitle.toHtmlEscaped());

        // A page without CLI commands has only its notes
        if ( !area.commands.isEmpty())
        {
            html += QString( "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"5\" style=\"font-size:8.5pt;\">"
                             "<tr style=\"color:#ffffff; font-weight:bold;\" bgcolor=\"%1\">"
                             "<td width=\"20%\">Command</td><td width=\"36%\">Device answers</td>"
                             "<td width=\"21%\">Used for</td><td width=\"13%\">Source</td><td width=\"10%\">Needed</td></tr>" )
                    .arg( DEVICEINTERFACE_PDF_HEADER );
        }

        for ( int i = 0; i < area.commands.size(); i++ )
        {
            const DeviceInterfaceCommand &cmd = area.commands.at( i );

            QString call = QString( "<span style=\"font-family:'%1'; font-weight:bold;\">%2</span>" )
                           .arg( DEVICEINTERFACE_CODE_FONT, cmd.command.toHtmlEscaped());
            if ( !cmd.args.isEmpty())
                call += QString( " <span style=\"font-family:'%1'; color:%2;\">%3</span>" )
                        .arg( DEVICEINTERFACE_CODE_FONT, DEVICEINTERFACE_PDF_DIM, cmd.args.toHtmlEscaped());

            html += QString( "<tr bgcolor=\"%1\"><td>%2</td><td>%3</td><td>%4</td>"
                             "<td style=\"color:%5;\">%6</td><td style=\"color:%7;\">%8</td></tr>" )
                    .arg(( 0 == i % 2 ) ? DEVICEINTERFACE_PDF_ROW_EVEN : DEVICEINTERFACE_PDF_ROW_ODD, call,
                         DeviceInterface_RichText( cmd.answer ), DeviceInterface_RichText( cmd.use ),
                         cmd.library ? DEVICEINTERFACE_PDF_ACCENT : DEVICEINTERFACE_PDF_DIM,
                         cmd.library ? "CLI&nbsp;module" : "Application",
                         cmd.required ? DEVICEINTERFACE_PDF_TEXT : DEVICEINTERFACE_PDF_DIM,
                         cmd.required ? "required" : "optional" );
        }
        if ( !area.commands.isEmpty()) html += "</table>";

        if ( !area.notes.isEmpty()) html += DeviceInterface_List( area.notes );
    }

    return html + "</body></html>";
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Description as a PDF file (A4)
*
* @param[in]    path        - File to write, overwritten
* @param[in]    appVersion  - Tool version written in the heading
* @return   Empty on success, else the error text
*/
////////////////////////////////////////////////////////////////////////////////
QString DeviceInterface::writePdf(const QString &path, const QString &appVersion)
{
    // An old file must not pass the check below
    QFile::remove( path );

    {
        QPdfWriter writer( path );
        writer.setPageSize( QPageSize( QPageSize::A4 ));
        writer.setPageMargins( QMarginsF( 15, 15, 15, 15 ), QPageLayout::Millimeter );
        writer.setResolution( DEVICEINTERFACE_PDF_DPI );
        writer.setTitle( "Shell utility device API" );
        writer.setCreator( QString( "Shell utility V%1" ).arg( appVersion ));

        // Laid out for the writer: without a page size print() adds its own
        // 2 cm margins and the tables get too narrow
        QTextDocument doc;
        doc.documentLayout()->setPaintDevice( &writer );
        doc.setPageSize( writer.pageLayout().paintRectPixels( writer.resolution()).size());
        doc.setDocumentMargin( 0 );
        doc.setHtml( toHtml( appVersion ));
        doc.print( &writer );
    }

    // QPdfWriter reports no errors: check that the file was written
    const QFileInfo info( path );
    if ( !info.exists() || ( 0 == info.size()))
        return QString( "Cannot write %1" ).arg( QDir::toNativeSeparators( path ));

    return QString();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
