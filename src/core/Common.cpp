// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      Common.cpp
*@brief     Common application utilities
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup COMMON
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "Common.h"

#include <QStringList>
#include <QStringDecoder>

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Classify a received line as numeric stream data
*
*           A line is stream (numeric) data when every comma-separated token is
*           either a valid number or the literal "nan" (case-insensitive).
*
*           Valid number token:
*             - First character: digit or '-'
*             - If first char is '-', second char MUST be a digit
*               (rejects separator lines like "---...---")
*             - Remaining characters: digit, '.', 'e', 'E', '+', '-'
*               (covers integers, decimals, scientific notation 1.23e-4)
*
*           "nan" token is explicitly allowed so that a device reporting a
*           missing channel as NaN does not break stream classification.
*
*           Examples returning true:
*             "1234.5,12.3,45.6"
*             "nan,-0.5,1.23e-4"
*             "-1,nan,nan"
*
*           Examples returning false:
*             "OK,42"
*             "ERR,reason"
*             "--------------------------------------------------------"
*
*           par_info rows of string (7) and byte array (8) parameters never
*           match: their Unit field is always empty, and an empty token is
*           not a number. A hex value alone could look like one ("1E10").
*
* @param[in]    text    - Received line to classify
* @return       true if the line contains only numeric / NaN tokens
*/
////////////////////////////////////////////////////////////////////////////////
bool CommonIsReceivedNewLineStream(const QString &text)
{
    if (text.isEmpty())
        return false;

    // Quick pre-filter: stream lines start with a digit, '-', or 'n'/'N' (for "nan,...")
    const QChar first = text[0].toLower();
    if (!first.isDigit() && first != QChar('-') && first != QChar('n'))
        return false;

    // Validate every comma-separated token
    const QStringList tokens = text.split(QChar(','));

    for (const QString &rawToken : tokens)
    {
        const QString t = rawToken.trimmed();

        if (t.isEmpty())
            return false;

        // "nan" is explicitly allowed (case-insensitive)
        if (t.compare(QLatin1String("nan"), Qt::CaseInsensitive) == 0)
            continue;

        // Otherwise the token must be a valid number
        if (!t[0].isDigit() && t[0] != QChar('-'))
            return false;

        // A leading '-' must be followed by a digit — rejects "---", "-", "--" etc.
        if (t[0] == QChar('-') && (t.size() < 2 || !t[1].isDigit()))
            return false;

        for (int i = 1; i < t.size(); i++)
        {
            const QChar ch = t[i];
            if (!ch.isDigit()
                    && ch != QChar('.')
                    && ch != QChar('e')
                    && ch != QChar('E')
                    && ch != QChar('+')
                    && ch != QChar('-'))
            {
                return false;
            }
        }
    }

    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Decode a received text line from the serial port
*
*           Valid UTF-8 is decoded as UTF-8, as always. A line that is not
*           valid UTF-8 is decoded as Latin-1, one character per byte: string
*           parameters hold device font codes 0x80..0xFF that are not UTF-8,
*           and a par_set must send back exactly the bytes that were read.
*
* @param[in]    raw     - Line bytes without terminator
* @return       Text
*/
////////////////////////////////////////////////////////////////////////////////
QString CommonDecodeLine(const QByteArray &raw)
{
    // The decoder only tells whether the bytes are valid UTF-8 (it converts
    // when its result is taken); the text comes from fromUtf8 as before
    QStringDecoder utf8( QStringDecoder::Utf8, QStringDecoder::Flag::Stateless );
    const QString  check = utf8.decode( raw );
    Q_UNUSED( check );

    return utf8.hasError() ? QString::fromLatin1( raw ) : QString::fromUtf8( raw );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bytes of a line termination typed by the user
*
*           Printable ASCII and the escapes \r \n \t \0 \\ and \xHH, 1 to
*           COMMON_LINE_TERMINATION_MAX bytes.
*
* @param[in]    text    - Typed text, e.g. "\r\n" (four characters)
* @param[out]   error   - Why it cannot be used, may be nullptr
* @return       Bytes, empty when the text cannot be used
*/
////////////////////////////////////////////////////////////////////////////////
QByteArray CommonParseTermination(const QString &text, QString *error)
{
    const auto fail = [error](const QString &reason)
    {
        if ( nullptr != error ) *error = reason;
        return QByteArray();
    };

    QByteArray bytes;

    for ( qsizetype i = 0; i < text.size(); i++ )
    {
        const QChar ch = text[i];

        if (( ch.unicode() < 0x20 ) || ( ch.unicode() > 0x7E ))
        {
            return fail( QString( "\"%1\" is not a plain character, write it as \\xHH." ).arg( ch ));
        }

        if ( '\\' != ch )
        {
            bytes.append( ch.toLatin1());
            continue;
        }

        const QChar code = ( ++i < text.size()) ? text[i] : QChar();

        if      ( 'r'  == code ) bytes.append( '\r' );
        else if ( 'n'  == code ) bytes.append( '\n' );
        else if ( 't'  == code ) bytes.append( '\t' );
        else if ( '0'  == code ) bytes.append( '\0' );
        else if ( '\\' == code ) bytes.append( '\\' );
        else if ( 'x'  == code )
        {
            const QString hex = text.mid( i + 1, 2 );
            bool ok = ( 2 == hex.size()) && hex[0].isLetterOrNumber() && hex[1].isLetterOrNumber();
            const uint value = ok ? hex.toUInt( &ok, 16 ) : 0;

            if ( !ok ) return fail( "\\x needs two hex digits, e.g. \\x0D." );

            bytes.append( static_cast<char>( value ));
            i += 2;
        }
        else
        {
            return fail( "After \\ only r, n, t, 0, xHH or another \\ is possible." );
        }
    }

    if ( bytes.isEmpty()) return fail( "Enter at least one character." );

    if ( bytes.size() > COMMON_LINE_TERMINATION_MAX )
    {
        return fail( QString( "At most %1 bytes are possible." ).arg( COMMON_LINE_TERMINATION_MAX ));
    }

    return bytes;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
