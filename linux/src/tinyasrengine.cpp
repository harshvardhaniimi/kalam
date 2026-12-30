#include "tinyasrengine.h"

#include <QFile>

#include "kalam_tinyasr.h"

TinyAsr::TinyAsr(const QString &directory, QObject *parent)
    : QObject(parent),
      m_engine(kalam_tinyasr_new(QFile::encodeName(directory).constData())),
      m_worker(new QObject) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread.setObjectName("tinyasr");
    m_thread.start();
}

TinyAsr::~TinyAsr() {
    // Quitting doesn't wait for a long file.
    kalam_tinyasr_cancel(m_engine);
    m_thread.quit();
    m_thread.wait();
    kalam_tinyasr_free(m_engine);
}

void TinyAsr::load(const QString &language) {
    // A pack that can't be loaded is reported when there is audio for it.
    QMetaObject::invokeMethod(m_worker, [engine = m_engine, code = language.toUtf8()] {
        kalam_tinyasr_warm(engine, code.constData(), nullptr, 0);
    });
}

void TinyAsr::unload() {
    QMetaObject::invokeMethod(m_worker, [engine = m_engine] { kalam_tinyasr_unload(engine); });
}

void TinyAsr::transcribe(const QVector<float> &samples, const QString &language, const QString &mode, Callback done) {
    QMetaObject::invokeMethod(m_worker, [this, samples, code = language.toUtf8(), native = mode == "transcribe",
                                         done = std::move(done)] {
        char problem[256] = "";
        char *heard = kalam_tinyasr_transcribe(m_engine, code.constData(), native, samples.constData(),
                                               size_t(samples.size()), problem, sizeof problem);
        const QString text = QString::fromUtf8(heard);
        const QString error = !heard          ? tr("TinyASR could not transcribe that: %1").arg(QString::fromUtf8(problem))
                              : text.isEmpty() ? tr("No speech was detected.")
                                               : QString();
        kalam_tinyasr_free_text(heard);
        QMetaObject::invokeMethod(this, [text, error, done] { done(text, error); });
    });
}
