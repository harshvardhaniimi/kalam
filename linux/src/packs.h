#pragma once

#include <QCryptographicHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <QVariantList>

#include "kalam_tinyasr.h"

class QFile;
class QNetworkReply;

// TinyASR's language packs, downloaded from Telegram's page on Hugging Face
// into ~/.local/share/kalam/models/tinyasr. Each file is checked against the
// catalogue's checksum before it is unpacked.
class Packs : public QObject {
    Q_OBJECT

public:
    // Tests point `source` at a local server.
    explicit Packs(const QString &directory, const QUrl &source = {}, QObject *parent = nullptr);
    ~Packs() override;

    QString directory() const { return m_directory; }
    static bool isKnown(const QString &id);
    bool isInstalled(const QString &id) const;

    // Whether a language ("auto", "hi") can be transcribed now, and the id of
    // the pack that does or would do it ("" when there is none).
    bool covers(const QString &language) const;
    QString packFor(const QString &language) const;
    static QString name(const QString &id);

    // The catalogue with each pack's install and download state, for QML.
    QVariantList list() const;

    QString downloading() const { return m_downloading; }
    void download(const QString &id);
    void cancel();
    bool remove(const QString &id);

signals:
    void changed();
    void downloadFinished(const QString &id);
    void downloadFailed(const QString &id, const QString &message);

private:
    void fetchNext();
    QString keep(const kalam_tinyasr_file *file);
    void finish(const QString &error);

    QString m_directory;
    QUrl m_source;
    QNetworkAccessManager m_network;
    QNetworkReply *m_reply = nullptr;
    QFile *m_part = nullptr;
    QCryptographicHash m_checksum{QCryptographicHash::Sha256};
    QString m_downloading;
    // The first download also brings the voice and language detectors.
    QList<const kalam_tinyasr_file *> m_waiting;
    quint64 m_expected = 0, m_received = 0;
    double m_progress = 0;
};
