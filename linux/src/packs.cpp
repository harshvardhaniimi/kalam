#include "packs.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QVariantMap>

namespace {
const kalam_tinyasr_pack *find(const QString &id) {
    return kalam_tinyasr_find(id.toUtf8().constData());
}
}

Packs::Packs(const QString &directory, const QUrl &source, QObject *parent)
    : QObject(parent), m_directory(directory), m_source(source.isEmpty() ? QUrl(kalam_tinyasr_source) : source) {}

Packs::~Packs() {
    cancel();
}

bool Packs::isKnown(const QString &id) {
    return find(id) != nullptr;
}

QString Packs::name(const QString &id) {
    const auto *pack = find(id);
    return pack ? QString::fromUtf8(pack->name) : QString();
}

bool Packs::isInstalled(const QString &id) const {
    const auto *pack = find(id);
    return pack && kalam_tinyasr_installed(QFile::encodeName(m_directory).constData(), pack);
}

QString Packs::packFor(const QString &language) const {
    const auto *pack =
        kalam_tinyasr_pack_for(QFile::encodeName(m_directory).constData(), language.toUtf8().constData());
    return pack ? QString::fromUtf8(pack->id) : QString();
}

bool Packs::covers(const QString &language) const {
    return isInstalled(packFor(language));
}

QVariantList Packs::list() const {
    QVariantList list;
    size_t count;
    const kalam_tinyasr_pack *packs = kalam_tinyasr_packs(&count);
    for (size_t i = 0; i < count; ++i) {
        const QString id = QString::fromUtf8(packs[i].id);
        const bool downloading = m_downloading == id;
        list.append(QVariantMap{
            {"id", id},
            {"name", QCoreApplication::translate("Packs", packs[i].name)},
            {"note", *packs[i].note ? QCoreApplication::translate("Packs", packs[i].note) : QString()},
            {"size", QString("%1 MB").arg(qRound(double(packs[i].file.download_size) / 1e6))},
            {"suggested", i < 2},
            {"installed", isInstalled(id)},
            {"downloading", downloading},
            {"progress", downloading ? m_progress : 0.0}});
    }
    return list;
}

void Packs::download(const QString &id) {
    const auto *pack = find(id);
    if (!m_downloading.isEmpty() || !pack || isInstalled(id))
        return;
    QDir().mkpath(m_directory);

    m_waiting.clear();
    size_t count;
    const kalam_tinyasr_file *shared = kalam_tinyasr_shared_files(&count);
    for (size_t i = 0; i < count; ++i)
        if (quint64(QFileInfo(m_directory + "/" + shared[i].name).size()) != shared[i].size)
            m_waiting.append(&shared[i]);
    m_waiting.append(&pack->file);
    m_expected = m_received = 0;
    for (const auto *file : std::as_const(m_waiting))
        m_expected += file->download_size;
    m_downloading = id;
    m_progress = 0;
    emit changed();
    fetchNext();
}

void Packs::fetchNext() {
    if (m_waiting.isEmpty()) {
        finish({});
        return;
    }
    const kalam_tinyasr_file *file = m_waiting.first();
    m_part = new QFile(m_directory + "/" + file->name + ".gz", this);
    if (!m_part->open(QIODevice::WriteOnly)) {
        finish(tr("Could not write to %1.").arg(m_directory));
        return;
    }
    m_checksum.reset();

    QNetworkRequest request(QUrl(m_source.toString() + file->name + ".gz"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    // The files are already compressed; ask for them as they are.
    request.setRawHeader("Accept-Encoding", "identity");
    m_reply = m_network.get(request);
    connect(m_reply, &QNetworkReply::readyRead, this, [this] {
        const QByteArray bytes = m_reply->readAll();
        m_part->write(bytes);
        m_checksum.addData(bytes);
        m_received += quint64(bytes.size());
        const double progress = std::min(1.0, double(m_received) / double(m_expected));
        // Whole percents are plenty for a progress bar.
        if (int(progress * 100) != int(m_progress * 100)) {
            m_progress = progress;
            emit changed();
        }
    });
    connect(m_reply, &QNetworkReply::finished, this, [this, file] {
        const QString problem = m_reply->error() == QNetworkReply::NoError ? keep(file) : m_reply->errorString();
        m_reply->deleteLater();
        m_reply = nullptr;
        if (!problem.isEmpty()) {
            finish(problem);
            return;
        }
        m_waiting.removeFirst();
        fetchNext();
    });
}

// Checks a finished download and unpacks it. Returns what went wrong, if
// anything; either way the download itself is gone.
QString Packs::keep(const kalam_tinyasr_file *file) {
    const QByteArray rest = m_reply->readAll();
    m_part->write(rest);
    m_checksum.addData(rest);
    const bool written = m_part->error() == QFileDevice::NoError && m_part->flush();
    m_part->close();
    QString problem;
    if (!written)
        problem = tr("Could not write to %1.").arg(m_directory);
    else if (m_checksum.result().toHex() != file->sha256)
        problem = tr("The download was damaged. Try again.");
    else if (!kalam_tinyasr_unpack(QFile::encodeName(m_part->fileName()).constData(),
                                   QFile::encodeName(m_directory).constData(), file, nullptr, 0))
        problem = tr("Could not write to %1.").arg(m_directory);
    m_part->remove();
    delete m_part;
    m_part = nullptr;
    return problem;
}

void Packs::finish(const QString &error) {
    const QString id = m_downloading;
    if (m_part) {
        m_part->remove();
        delete m_part;
        m_part = nullptr;
    }
    m_waiting.clear();
    m_downloading.clear();
    m_progress = 0;
    emit changed();
    if (error.isEmpty())
        emit downloadFinished(id);
    else if (error != "cancelled")
        emit downloadFailed(id, error);
}

void Packs::cancel() {
    if (m_downloading.isEmpty() || !m_reply)
        return;
    // abort() emits finished; drop that connection and tidy up here.
    m_reply->disconnect(this);
    m_reply->abort();
    m_reply->deleteLater();
    m_reply = nullptr;
    finish("cancelled");
}

bool Packs::remove(const QString &id) {
    const auto *pack = find(id);
    const bool removed = pack && QFile::remove(m_directory + "/" + pack->file.name);
    emit changed();
    return removed;
}
