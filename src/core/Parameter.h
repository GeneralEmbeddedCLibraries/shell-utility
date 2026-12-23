// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      Parameter.h
*@brief     Device parameter model
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PARAMETER_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef PARAMETER_H
#define PARAMETER_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QWidget>
#include <QByteArray>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// A string or byte array holds at most this many characters or bytes
#define PARAMETER_DATA_MAX          ( 254 )

// Longest command line the device takes, "par_set <id>,<value>" and line end
#define PARAMETER_CLI_LINE_MAX      ( 1022 )

////////////////////////////////////////////////////////////////////////////////
// Parameter class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Parameter types (Type column of par_info)
 */
enum ParameterType
{
    ePARAMETER_TYPE_U8 = 0,     /**<uint8_t */
    ePARAMETER_TYPE_U16,        /**<uint16_t */
    ePARAMETER_TYPE_U32,        /**<uint32_t */
    ePARAMETER_TYPE_I8,         /**<int8_t */
    ePARAMETER_TYPE_I16,        /**<int16_t */
    ePARAMETER_TYPE_I32,        /**<int32_t */
    ePARAMETER_TYPE_FLOAT,      /**<float */
    ePARAMETER_TYPE_STRING,     /**<Text in double quotes, Min/Max are the length */
    ePARAMETER_TYPE_BYTES,      /**<Hex digits, Min/Max are the length in bytes */
};

/**
 *  Value text format (Display as DEC/HEX/BIN in the PAR menu)
 */
enum ParameterFormat
{
    ePARAMETER_FORMAT_DEC = 0,  /**<Value as the device sent it */
    ePARAMETER_FORMAT_HEX,      /**<hexText() */
    ePARAMETER_FORMAT_BIN,      /**<binText() */
};

/**
 *  Represents a single device parameter parsed from a par_info CSV response.
 *  Instances are value-copyable and owned by the QVector in ParMenu.
 *
 *  Value texts passed around (setValueStr, getValueStr, par_set values) are
 *  in the CLI form: numbers as the device sends them, a string in double
 *  quotes with '"' doubled, a byte array as upper-case hex. displayText()
 *  is the form shown to the user.
 */
class Parameter
{
public:
    Parameter(void);
    Parameter(const QString groupe, const QString id, const QString name,
              const QString value, const QString unit,
              const QString def, const QString min, const QString max,
              const bool rw, const bool persistance,
              const int type, const QString desc);
    ~Parameter();

    // par_info row and CSV file helpers
    // Bytes of the line termination, counted in the length of a command
    static void        setLineEndSize (const int bytes) { s_lineEndSize = bytes; }

    static QStringList splitCsv     (const QString &line);
    static QString     csvUnquote   (const QString &field);
    static QString     csvQuote     (const QString &text);
    static QString     csvField     (const QString &field);
    static bool        parseHex     (const QString &text, QByteArray *bytes);
    static QString     bytesToHex   (const QByteArray &bytes, const bool spaced);

    bool    isNumeric       (void) const;
    bool    isInteger       (void) const;
    bool    isString        (void) const;
    bool    isByteArray     (void) const;
    bool    isChanged       (void) const;
    QString displayText     (void) const;
    QString defaultText     (void) const;
    QString defaultCliValue (void) const;
    int     dataLength      (void) const;
    bool    getBytes        (QByteArray *out) const;
    QString lengthUnit      (void) const;
    QString lengthText      (void) const;
    QString editorPattern   (void) const;
    bool    cliValueFromInput (const QString &input, QString *cli, QString *error) const;
    bool    checkCliValue   (const QString &cli, QString *error) const;

    QString getGroupe       (void) const;
    QStringList getGroupePath (void) const;
    void    setGroupePath   (const QStringList &path);
    QString getId           (void) const;
    QString getName         (void) const;
    float   getValue        (void) const;
    QString getValueStr     (void) const;
    void    setValueStr     (const QString value);
    QString getUnit         (void) const;
    QString getDescribtion  (void) const;
    float   getMin          (void) const;
    float   getMax          (void) const;
    float   getDef          (void) const;
    bool    getPersistance  (void) const;
    int     getType         (void) const;
    QString getTypeStr      (void) const;
    QString formatValue     (const double value) const;
    QString toCliValue      (const double value) const;
    QString inputPattern    (void) const;
    int     bitWidth        (void) const;
    quint32 rawBits         (void) const;
    QString hexText         (void) const;
    QString binText         (void) const;
    QString formatText      (const int format) const;
    int     getAccess       (void) const;
    QString getAccessStr    (void) const;

    bool isValid() const { return valid; }

private:
    static inline int s_lineEndSize = 2;     // CR LF

    bool    checkData       (const QString &text, const QByteArray &bytes, QString *error) const;
    QString cliLineError    (const QString &cli) const;

    // String (type 7) value and default, one character per device byte (Latin-1)
    QString     text;
    QString     defText;
    // Byte array (type 8) value and default
    QByteArray  bytes;
    QByteArray  defBytes;
    // The byte array value was valid hex (else valueStr holds the text as sent)
    bool        bytesOk = true;
    // Default as the device sent it (shown for unknown types)
    QString     defStr;

    QString groupe;         // Group key: groupePath joined by ':'
    QStringList groupePath; // Group names from the top level down
    QString id;
    QString name;
    float   value;
    QString valueStr;
    QString unit;
    float   def;
    float   min;
    float   max;
    bool    rw;
    bool    persistance;
    int     type;
    QString desc;
    bool    valid;
};

#endif // PARAMETER_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
