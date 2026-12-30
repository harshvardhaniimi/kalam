#pragma once

#include <QObject>
#include <QThread>
#include <QVector>
#include <functional>

struct kalam_tinyasr;

// Telegram's TinyASR, running inside Kalam. What to do with the audio is in
// ../../tinyasr, shared with the macOS app; this keeps it on a thread of its
// own, with the language pack loaded between dictations.
class TinyAsr : public QObject {
    Q_OBJECT

public:
    // Called with the transcript, or with an empty transcript and an error.
    using Callback = std::function<void(const QString &text, const QString &error)>;

    // `directory` is where Packs puts the language packs.
    explicit TinyAsr(const QString &directory, QObject *parent = nullptr);
    ~TinyAsr() override;

    // Loads the pack for a language ("auto", "hi") so the first dictation
    // is fast.
    void load(const QString &language);
    void unload();

    // `mode` is "codemix" (natural Hinglish) or "transcribe" (native
    // script), as for Sarvam.
    void transcribe(const QVector<float> &samples, const QString &language, const QString &mode, Callback done);

private:
    kalam_tinyasr *m_engine;
    QThread m_thread;
    QObject *m_worker;
};
