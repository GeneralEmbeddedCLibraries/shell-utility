// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      AppUpdater.h
*@brief     Online update of the application from the GitHub releases
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup APPUPDATER_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef APPUPDATER_H
#define APPUPDATER_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QObject>
#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QProcess>
#include <QUrl>

class QNetworkReply;

////////////////////////////////////////////////////////////////////////////////
// AppUpdater class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Checks the newest GitHub release (latest.json, written by
 *  scripts/make_manifest.py) and downloads the file for this system, SHA-256
 *  checked. Windows: a zip, installed after the application has quit, by
 *  resources/update.ps1 running the release's own install.ps1. Linux: an
 *  AppImage that replaces the running one.
 */
class AppUpdater : public QObject
{
    Q_OBJECT

public:
    struct Release
    {
        QString    version;
        QString    date;
        QUrl       url;         // Release file for this system
        QByteArray sha256;      // Hex, lower case
        qint64     size = 0;
        QString    notes;       // Markdown, from CHANGE_LOG.md
    };

    explicit AppUpdater(QObject *parent = nullptr);

    void check          (void);
    void download       (void);
    void cancel         (void);
    void unpack         (void);
    bool startInstall   (QString *error);

    bool           isAvailable  (void) const { return m_available; }
    const Release &release      (void) const { return m_release; }

    static bool    isInstalled  (void);
    static bool    isAptPackage (void);

signals:
    void checkFinished      (const QString &error);
    void downloadProgress   (qint64 received, qint64 total);
    void downloadFinished   (const QString &error);
    void unpackFinished     (const QString &error);

private:
    QNetworkAccessManager   m_network;
    QPointer<QNetworkReply> m_reply;
    QFile                   m_file;
    QCryptographicHash      m_hash { QCryptographicHash::Sha256 };
    QProcess                m_unpack;

    Release m_release;
    bool    m_available = false;
    QString m_packageDir;           // Unpacked release folder (has install.ps1)

    static QString workDir  (void);

    void checkReplyFinished     (void);
    void downloadReplyFinished  (void);
    void unpackProcessFinished  (int exitCode, QProcess::ExitStatus status);
};

#endif // APPUPDATER_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
