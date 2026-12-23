// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      Parameter.cpp
*@brief     Device parameter model
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup PARAMETER
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "Parameter.h"

#include <QStringList>
#include <QRegularExpression>
#include <cmath>
#include <cstring>

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Default constructor — creates an invalid (sentinel) parameter
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
Parameter::Parameter() : groupe(), id(), name(), value(), unit(), def(), min(), max(), rw(), persistance(), type(), desc(), valid(false)
{
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Full constructor — creates a valid parameter from parsed CSV fields
*
*           Numeric types (0..6) take default and limits as numbers. String
*           (7) and byte array (8) take Min and Max as the length limits and
*           the default in its CLI form (quoted text, hex). An unknown type
*           keeps the texts as sent and is read-only.
*
* @param[in]    groupe      - Parameter group name
* @param[in]    id          - Parameter identifier string
* @param[in]    name        - Human-readable parameter name
* @param[in]    value       - Current value, CLI form (see setValueStr)
* @param[in]    unit        - Physical unit string (e.g. "°C", "V")
* @param[in]    def         - Default value, CLI form
* @param[in]    min         - Minimum value, or minimum length (types 7, 8)
* @param[in]    max         - Maximum value, or maximum length (types 7, 8)
* @param[in]    rw          - Read/write access flag (true = RW, false = RO)
* @param[in]    persistance - Persistence flag (true = stored in NVM)
* @param[in]    type        - Type identifier (0–8, see getTypeStr)
* @param[in]    desc        - Human-readable description string
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
Parameter::Parameter(const QString groupe, const QString id, const QString name, const QString value, const QString unit, const QString def, const QString min, const QString max, const bool rw, const bool persistance, const int type, const QString desc)
{
    this->groupe      = groupe;
    this->groupePath  = groupe.isEmpty() ? QStringList() : QStringList{ groupe };
    this->id          = id;
    this->name        = name;
    this->unit        = unit;
    this->persistance = persistance;
    this->type        = type;
    this->desc        = desc;
    this->defStr      = def;
    this->valid       = true;

    if ( isString() || isByteArray())
    {
        // Length limits are integers; a missing one allows the full length
        bool okMin = false;
        bool okMax = false;
        const int lo = min.trimmed().toInt( &okMin );
        const int hi = max.trimmed().toInt( &okMax );

        this->min = okMin ? lo : 0;
        this->max = okMax ? hi : PARAMETER_DATA_MAX;
        this->def = 0.0f;

        if ( isString()) defText = csvUnquote( def );
        else             parseHex( def, &defBytes );
    }
    else
    {
        this->def = def.trimmed().toFloat();
        this->min = min.trimmed().toFloat();
        this->max = max.trimmed().toFloat();
    }

    // Unknown type: shown with the raw text, never written
    this->rw = rw && ( isNumeric() || isString() || isByteArray());

    setValueStr( value );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Destructor
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
Parameter::~Parameter()
{
    // TODO: ...
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get parameter group key: the full group path, levels joined by ':'
*
*           Unique also when the same subgroup name sits under two parents
*           ("Motor:Limits"), so everything that keys by
*           group (collapse, search, export) uses it.
*
* @return   Group key, empty for the root group
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getGroupe() const
{
    return this->groupe;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get parameter group path: group names from the top level down
*
* @return   Path, empty for the root group
*/
////////////////////////////////////////////////////////////////////////////////
QStringList Parameter::getGroupePath() const
{
    return this->groupePath;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set the group path (par_info group line, up to 3 levels)
*
*           A malformed group line is passed as one name holding the whole
*           text, so it shows as one flat group.
*
* @param[in]    path    - Group names from the top level down, empty for root
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void Parameter::setGroupePath(const QStringList &path)
{
    this->groupePath = path;
    this->groupe     = path.join( QLatin1Char( ':' ));
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get parameter identifier string
*
* @return   Parameter ID
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getId() const
{
    return this->id;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get human-readable parameter name
*
* @return   Parameter name
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getName() const
{
    return this->name;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get current parameter value as a float
*
* @return   Current value
*/
////////////////////////////////////////////////////////////////////////////////
float Parameter::getValue() const
{
    return this->value;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get current parameter value as a string
*
* @return   Current value string (as received from the device)
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getValueStr() const
{
    return this->valueStr;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Set parameter value from string, as the device reports it
*
*           Also for read-only parameters: a read (par_get, CTRL) brings their
*           current value. Writes of read-only parameters are blocked where
*           they start (no value field for them), not here.
*
*           A string comes in double quotes with '"' doubled (taken as it is
*           without them), a byte array as hex. A hex text that is not valid
*           is kept and shown as sent.
*
* @param[in]    value   - New value, CLI form (number, quoted text, hex)
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void Parameter::setValueStr(const QString value)
{
    if ( isString())
    {
        this->text     = csvUnquote( value );
        this->valueStr = csvQuote( this->text );
        this->value    = 0.0f;
        return;
    }

    if ( isByteArray())
    {
        this->bytesOk  = parseHex( value, &this->bytes );
        this->valueStr = this->bytesOk ? bytesToHex( this->bytes, false ) : value;
        this->value    = 0.0f;
        return;
    }

    this->value    = value.toFloat();
    this->valueStr = value;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get physical unit string
*
* @return   Unit string (e.g. "°C", "V", "%")
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getUnit() const
{
    return this->unit;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get human-readable parameter description
*
* @return   Description string
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getDescribtion() const
{
    return this->desc;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get minimum allowed value
*
* @return   Minimum value
*/
////////////////////////////////////////////////////////////////////////////////
float Parameter::getMin() const
{
    return this->min;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get maximum allowed value
*
* @return   Maximum value
*/
////////////////////////////////////////////////////////////////////////////////
float Parameter::getMax() const
{
    return this->max;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get default (factory) value
*
* @return   Default value
*/
////////////////////////////////////////////////////////////////////////////////
float Parameter::getDef() const
{
    return this->def;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get persistence flag
*
* @return   true if the parameter is stored in NVM
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::getPersistance() const
{
    return this->persistance;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get numeric type identifier
*
* @return   Type identifier (0 = uint8_t … 6 = float)
*/
////////////////////////////////////////////////////////////////////////////////
int Parameter::getType() const
{
    return this->type;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get type identifier as a human-readable string
*
* @return   Type string (e.g. "uint8_t", "float", "string"), "type N" for an
*           unknown type
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getTypeStr() const
{
    const QString type_str[9] = { "uint8_t", "uint16_t", "uint32_t", "int8_t", "int16_t", "int32_t", "float",
                                  "string", "byte array" };

    if (( getType() >= 0 ) && ( getType() < 9 ))
    {
        return type_str[getType()];
    }

    return QString( "type %1" ).arg( getType());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Numeric parameter: integer types and float (0..6)
*
* @return   true for a number, false for string, byte array and unknown types
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::isNumeric() const
{
    return ( getType() >= ePARAMETER_TYPE_U8 ) && ( getType() <= ePARAMETER_TYPE_FLOAT );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Integer parameter: uint8_t .. int32_t (0..5)
*
* @return   true for an integer type
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::isInteger() const
{
    return ( getType() >= ePARAMETER_TYPE_U8 ) && ( getType() <= ePARAMETER_TYPE_I32 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    String parameter (type 7)
*
* @return   true for a string
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::isString() const
{
    return ( ePARAMETER_TYPE_STRING == getType());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Byte array parameter (type 8)
*
* @return   true for a byte array
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::isByteArray() const
{
    return ( ePARAMETER_TYPE_BYTES == getType());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Format a value of this parameter for display
*
*           Integer types are shown without decimal places, float with 3.
*           String and byte array: a length, no decimal places.
*
* @param[in]    value   - Value, e.g. a streamed sample
* @return       Formatted value without unit
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::formatValue(const double value) const
{
    const bool integer = isInteger() || isString() || isByteArray();

    return QString::number( value, 'f', integer ? 0 : 3 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Format a value of this parameter as sent in par_set
*
*           Integer types without decimal places, float with all
*           significant digits. String and byte array: a length (Min, Max),
*           their values go through cliValueFromInput / defaultCliValue.
*
* @param[in]    value   - Value
* @return       Value text for the device CLI
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::toCliValue(const double value) const
{
    const bool integer = isInteger() || isString() || isByteArray();

    return integer ? QString::number( value, 'f', 0 ) : QString::number( value, 'g', 9 );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Pattern of a value typed for this parameter
*
*           Numbers only: integer types without decimals, float with a
*           decimal point. A sign is allowed only when the range has
*           negative values. For a QRegularExpressionValidator, which lets
*           partial input through while typing (e.g. "-").
*
*           Numeric types only; editors use editorPattern().
*
* @return   Regular expression
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::inputPattern() const
{
    const bool    integer = isInteger();
    const QString sign    = ( getMin() < 0.0f ) ? QStringLiteral( "[-+]?" ) : QStringLiteral( "[+]?" );

    return integer ? sign + QStringLiteral( "\\d+" )
                   : sign + QStringLiteral( "(\\d+([.]\\d*)?|[.]\\d+)" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Size of the parameter type in bits
*
* @return   8 (uint8_t, int8_t), 16 (uint16_t, int16_t) or 32 (32-bit types, float)
*/
////////////////////////////////////////////////////////////////////////////////
int Parameter::bitWidth() const
{
    // Types 0..5 are uint8_t, uint16_t, uint32_t, int8_t, int16_t, int32_t, 6 is float
    switch ( getType())
    {
        case 0:
        case 3:
            return 8;

        case 1:
        case 4:
            return 16;

        default:
            return 32;
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value as it is stored on the device, bitWidth() bits
*
*           Integers come from the device text (a float holds only 24 bits
*           exactly), negative ones in two's complement. Float gives its
*           IEEE 754 bits.
*
* @return   Raw bits, the unused high bits are 0
*/
////////////////////////////////////////////////////////////////////////////////
quint32 Parameter::rawBits() const
{
    if ( 6 == getType())
    {
        const float f    = getValue();
        quint32     bits = 0;

        memcpy( &bits, &f, sizeof( bits ));
        return bits;
    }

    bool   ok = false;
    qint64 v  = valueStr.trimmed().toLongLong( &ok );

    if ( !ok ) v = qint64( std::llround( double( getValue())));

    const quint64 mask = ( 1ull << bitWidth()) - 1;

    return quint32( quint64( v ) & mask );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value as hex text, digits by type size (Display as HEX)
*
* @return   E.g. "0x1A" for uint8_t, "0x0000001A" for uint32_t
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::hexText() const
{
    return "0x" + QString( "%1" ).arg( rawBits(), bitWidth() / 4, 16, QLatin1Char( '0' )).toUpper();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value as binary text in nibbles, bits by type size (Display as BIN)
*
* @return   E.g. "0001 1010" for uint8_t
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::binText() const
{
    const QString bits = QString( "%1" ).arg( rawBits(), bitWidth(), 2, QLatin1Char( '0' ));
    QStringList   nibbles;

    for ( int i = 0; i < bits.size(); i += 4 )
    {
        nibbles.append( bits.mid( i, 4 ));
    }

    return nibbles.join( ' ' );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value text in a format
*
* @param[in]    format  - ParameterFormat
* @return   Value as the device sent it, hexText() or binText();
*           displayText() for string, byte array and unknown types
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::formatText(const int format) const
{
    // HEX and BIN are numeric views
    if ( !isNumeric()) return displayText();

    switch ( format )
    {
        case ePARAMETER_FORMAT_HEX:
            return hexText();

        case ePARAMETER_FORMAT_BIN:
            return binText();

        default:
            return getValueStr();
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get read/write access flag as an integer
*
* @return   1 if RW, 0 if RO
*/
////////////////////////////////////////////////////////////////////////////////
int Parameter::getAccess() const
{
    return this->rw;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Get read/write access flag as a string
*
* @return   "RW" if writable, "RO" if read-only
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::getAccessStr() const
{
    return ( getAccess() ? "RW" : "RO" );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Split a par_info row or a CSV file line on commas outside double
*           quotes
*
*           A field is quoted only when it starts with '"' (after spaces);
*           inside it '""' is a quote and a comma belongs to the text. A '"'
*           later in a field is a plain character. Fields are trimmed, quotes
*           are kept: csvUnquote() takes them off.
*
* @param[in]    line    - Row
* @return   Fields
*/
////////////////////////////////////////////////////////////////////////////////
QStringList Parameter::splitCsv(const QString &line)
{
    QStringList fields;
    QString     field;
    bool        quoted     = false;
    bool        fieldStart = true;

    for ( int i = 0; i < line.size(); i++ )
    {
        const QChar c = line.at( i );

        if ( quoted )
        {
            field += c;

            if ( '"' == c )
            {
                // "" is a quote in the text, a single " ends the quoted part
                if (( i + 1 < line.size()) && ( '"' == line.at( i + 1 )))
                {
                    field += c;
                    i++;
                }
                else
                {
                    quoted = false;
                }
            }
        }
        else if ( ',' == c )
        {
            fields.append( field.trimmed());
            field.clear();
            fieldStart = true;
        }
        else
        {
            if ( fieldStart && ( '"' == c )) quoted = true;
            if ( !c.isSpace()) fieldStart = false;

            field += c;
        }
    }

    fields.append( field.trimmed());

    return fields;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Take the double quotes off a field: outer quotes go, '""' becomes '"'
*
* @param[in]    field   - Field as split by splitCsv()
* @return   Text; a field that is not quoted as it is
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::csvUnquote(const QString &field)
{
    if (( field.size() >= 2 ) && field.startsWith( '"' ) && field.endsWith( '"' ))
    {
        return field.mid( 1, field.size() - 2 ).replace( QStringLiteral( "\"\"" ), QStringLiteral( "\"" ));
    }

    return field;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Put a text in double quotes, '"' doubled (string value as sent)
*
* @param[in]    text    - Text
* @return   Quoted text, "\"\"" for an empty text
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::csvQuote(const QString &text)
{
    return '"' + QString( text ).replace( QStringLiteral( "\"" ), QStringLiteral( "\"\"" )) + '"';
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Quote a CSV field when it holds a separator, quote or line break
*
* @param[in]    field   - Field text
* @return   Field as written to a CSV file
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::csvField(const QString &field)
{
    if ( field.contains( ',' ) || field.contains( '"' ) || field.contains( '\n' )) return csvQuote( field );

    return field;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Decode hex text, two digits per byte, either case, spaces allowed
*
* @param[in]    text    - Hex text, empty for an empty array
* @param[out]   bytes   - Bytes, cleared when the text is not valid
* @return   false on another character or an odd number of digits
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::parseHex(const QString &text, QByteArray *bytes)
{
    QByteArray digits;

    bytes->clear();

    for ( const QChar c : text )
    {
        if ( c.isSpace()) continue;

        const bool hex = (( c >= '0' ) && ( c <= '9' )) || (( c >= 'A' ) && ( c <= 'F' )) || (( c >= 'a' ) && ( c <= 'f' ));
        if ( !hex ) return false;

        digits.append( char( c.unicode()));
    }

    if ( 0 != ( digits.size() % 2 )) return false;

    *bytes = QByteArray::fromHex( digits );
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bytes as upper-case hex
*
* @param[in]    bytes   - Bytes
* @param[in]    spaced  - A space between bytes ("0A 1B 2C", shown), else none
*                         ("0A1B2C", sent and exported)
* @return   Hex text
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::bytesToHex(const QByteArray &bytes, const bool spaced)
{
    return QString::fromLatin1( spaced ? bytes.toHex( ' ' ) : bytes.toHex()).toUpper();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value differs from the default (Show only changed, accent values)
*
*           Numbers as float, a string as text, a byte array as bytes. An
*           unknown type never counts as changed.
*
* @return   true if changed
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::isChanged() const
{
    if ( isNumeric())   return ( getDef() != getValue());
    if ( isString())    return ( this->text != this->defText );
    if ( isByteArray()) return !this->bytesOk || ( this->bytes != this->defBytes );

    return false;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value as shown: a number as sent, a string without its quotes, a
*           byte array as hex with a space between bytes
*
* @return   Text
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::displayText() const
{
    if ( isString())                 return this->text;
    if ( isByteArray() && bytesOk )  return bytesToHex( this->bytes, true );

    return getValueStr();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Default as shown, in the form of displayText()
*
* @return   Text
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::defaultText() const
{
    if ( isNumeric())   return QString::number( getDef());
    if ( isString())    return this->defText;
    if ( isByteArray()) return bytesToHex( this->defBytes, true );

    return this->defStr;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Default as sent in par_set (Set to default)
*
* @return   Number, quoted text or hex
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::defaultCliValue() const
{
    if ( isNumeric())   return toCliValue( getDef());
    if ( isString())    return csvQuote( this->defText );
    if ( isByteArray()) return bytesToHex( this->defBytes, false );

    return this->defStr;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Length of a string (characters) or byte array (bytes)
*
* @return   Length, 0 for other types
*/
////////////////////////////////////////////////////////////////////////////////
int Parameter::dataLength() const
{
    if ( isString())    return this->text.size();
    if ( isByteArray()) return this->bytes.size();

    return 0;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Bytes of a byte array value
*
* @param[out]   out     - Bytes of the value
* @return   true for a byte array whose device text is valid hex, else false
*           (out not changed)
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::getBytes(QByteArray *out) const
{
    if ( !isByteArray() || !this->bytesOk ) return false;

    *out = this->bytes;
    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Unit of the length limits
*
* @return   "characters", "bytes", empty for other types
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::lengthUnit() const
{
    if ( isString())    return QStringLiteral( "characters" );
    if ( isByteArray()) return QStringLiteral( "bytes" );

    return QString();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Length limits of a string or byte array as configured (Min..Max),
*           e.g. "1 .. 32 characters", or "16 bytes" when Min and Max match
*
* @return   Text, empty for other types
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::lengthText() const
{
    if ( !isString() && !isByteArray()) return QString();

    const QString min = toCliValue( getMin());
    const QString max = toCliValue( getMax());

    if ( min == max ) return QString( "%1 %2" ).arg( max, lengthUnit());

    return QString( "%1 .. %2 %3" ).arg( min, max, lengthUnit());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Pattern of a value field (QRegularExpressionValidator)
*
*           Numbers: inputPattern(). A string takes any text, a byte array
*           hex digits and spaces; cliValueFromInput() checks the rest and
*           says what is wrong.
*
* @return   Regular expression
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::editorPattern() const
{
    if ( isNumeric())   return inputPattern();
    if ( isString())    return QStringLiteral( ".*" );
    if ( isByteArray()) return QStringLiteral( "[0-9A-Fa-f\\s]*" );

    return QString();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Value as sent in par_set from what the user typed
*
*           String: the text as it is (no trim), at most PARAMETER_DATA_MAX
*           and within Min..Max characters, no control characters, every
*           character in Latin-1 (one device byte each); sent in quotes.
*           Byte array: hex with or without spaces, either case, an even
*           number of digits, Min..Max bytes; sent upper case without spaces.
*           Both: the whole command at most PARAMETER_CLI_LINE_MAX bytes.
*
* @param[in]    input   - Typed text
* @param[out]   cli     - Value for par_set
* @param[out]   error   - Why the value is refused
* @return   true if the value can be sent
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::cliValueFromInput(const QString &input, QString *cli, QString *error) const
{
    error->clear();

    if ( isNumeric())
    {
        *cli = input.trimmed();
        return true;
    }

    if ( isString())
    {
        if ( !checkData( input, QByteArray(), error )) return false;

        *cli = csvQuote( input );
    }
    else if ( isByteArray())
    {
        QByteArray data;

        if ( !parseHex( input, &data ))
        {
            QString digits = input;
            digits.remove( QRegularExpression( "\\s" ));

            *error = digits.contains( QRegularExpression( "[^0-9A-Fa-f]" ))
                   ? QStringLiteral( "Only hex digits (0-9, A-F) and spaces are allowed." )
                   : QString( "Two hex digits per byte: the value has an odd number of digits (%1)." ).arg( digits.size());
            return false;
        }

        if ( !checkData( QString(), data, error )) return false;

        *cli = bytesToHex( data, false );
    }
    else
    {
        *error = QString( "Unknown parameter type %1, the value cannot be written." ).arg( getType());
        return false;
    }

    *error = cliLineError( *cli );
    return error->isEmpty();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Check a string or byte array value in its par_set form before it
*           is sent (writes from the editor, Set to default, CSV import)
*
* @param[in]    cli     - Quoted text or hex
* @param[out]   error   - Why the value is refused
* @return   true if the value can be sent; always for numeric types (their
*           range check stays with the caller)
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::checkCliValue(const QString &cli, QString *error) const
{
    error->clear();

    if ( isNumeric()) return true;

    if ( isString())
    {
        const QString value = cli.trimmed();

        if (( value.size() < 2 ) || !value.startsWith( '"' ) || !value.endsWith( '"' ))
        {
            *error = QStringLiteral( "A string value is sent in double quotes." );
            return false;
        }

        if ( !checkData( csvUnquote( value ), QByteArray(), error )) return false;
    }
    else if ( isByteArray())
    {
        QByteArray data;

        if ( !parseHex( cli, &data ) || cli.contains( ' ' ))
        {
            *error = QStringLiteral( "A byte array is sent as hex digits, two per byte, without spaces." );
            return false;
        }

        if ( !checkData( QString(), data, error )) return false;
    }
    else
    {
        *error = QString( "Unknown parameter type %1, the value cannot be written." ).arg( getType());
        return false;
    }

    *error = cliLineError( cli );
    return error->isEmpty();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Check the content and length of a string or byte array value
*
* @param[in]    text    - String value (type 7)
* @param[in]    bytes   - Byte array value (type 8)
* @param[out]   error   - Why the value is refused
* @return   true if valid
*/
////////////////////////////////////////////////////////////////////////////////
bool Parameter::checkData(const QString &text, const QByteArray &bytes, QString *error) const
{
    int length = bytes.size();

    if ( isString())
    {
        length = text.size();

        for ( int i = 0; i < text.size(); i++ )
        {
            const ushort u = text.at( i ).unicode();

            if (( u < 0x20 ) || ( 0x7F == u ))
            {
                *error = QString( "Control characters are not allowed (character %1)." ).arg( i + 1 );
                return false;
            }

            if ( u > 0xFF )
            {
                *error = QString( "\"%1\" (character %2) is not in the device character set: "
                                  "only Latin-1 characters, one byte each, can be sent." ).arg( text.at( i )).arg( i + 1 );
                return false;
            }
        }
    }

    const int lo = qMax( 0, qRound( getMin()));
    const int hi = qMin( PARAMETER_DATA_MAX, qRound( getMax()));

    if (( length < lo ) || ( length > hi ))
    {
        *error = QString( "The length must be %1 to %2 %3, the value has %4." ).arg( lo ).arg( hi ).arg( lengthUnit()).arg( length );
        return false;
    }

    return true;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Check that "par_set <id>,<value>" with its line end fits the device line
*
* @param[in]    cli     - Value as sent
* @return   Why it does not fit, empty if it does
*/
////////////////////////////////////////////////////////////////////////////////
QString Parameter::cliLineError(const QString &cli) const
{
    // Command name as in ParMenu (gs_par_cmd), one byte per character (Latin-1)
    const int length = QStringLiteral( "par_set " ).size() + getId().size() + 1 + cli.size() + s_lineEndSize;

    if ( length > PARAMETER_CLI_LINE_MAX )
    {
        return QString( "The command would be %1 bytes long, the device takes at most %2 "
                        "(par_set, ID, value and line end)." ).arg( length ).arg( PARAMETER_CLI_LINE_MAX );
    }

    return QString();
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
