#ifndef KALAM_TINYASR_H
#define KALAM_TINYASR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Kalam's TinyASR engine: Telegram's on-device speech recognition with the
 * parts both Kalam apps need around it. The apps download the files and show
 * the settings; which pack to use, which language was spoken, and how to get
 * every word out of a recording are decided here, once. */

/* MARK: files */

/* A file to download from kalam_tinyasr_source and unpack. */
typedef struct {
    const char *name;       /* unpacked, "hi-mr-ur.tzf"; the download adds ".gz" */
    uint64_t download_size; /* bytes */
    uint64_t size;          /* bytes, unpacked */
    const char *sha256;     /* of the download, in lower-case hex */
} kalam_tinyasr_file;

/* A language pack. Lists of languages are codes separated by spaces. */
typedef struct {
    const char *id;
    const char *name;      /* "Hindi + Hinglish" */
    const char *note;      /* what else to know, or "" */
    const char *languages; /* what it can transcribe */
    const char *detected;  /* what Auto Detect may choose from it */
    kalam_tinyasr_file file;
} kalam_tinyasr_pack;

/* The packs, best first: when two hold the same language, the earlier one is
 * the more accurate. */
const kalam_tinyasr_pack *kalam_tinyasr_packs(size_t *count);
const kalam_tinyasr_pack *kalam_tinyasr_find(const char *id);

/* The voice detector and the language detector, which every pack needs. */
const kalam_tinyasr_file *kalam_tinyasr_shared_files(size_t *count);

/* Where the files are: this address followed by the name and ".gz". It names
 * one revision, because the library reads only the pack format it knows. */
extern const char *const kalam_tinyasr_source;

/* Unpacks a finished download. The file appears under its own name only when
 * it is whole. */
bool kalam_tinyasr_unpack(const char *download, const char *directory, const kalam_tinyasr_file *file,
                          char *error, size_t error_size);

/* Whether the pack and the shared files are in `directory`. */
bool kalam_tinyasr_installed(const char *directory, const kalam_tinyasr_pack *pack);

/* The pack for a language ("auto", "hi"): the installed one, or else the one
 * to download. NULL when no pack has the language. */
const kalam_tinyasr_pack *kalam_tinyasr_pack_for(const char *directory, const char *language);

/* MARK: engine */

typedef struct kalam_tinyasr kalam_tinyasr;

/* An engine that reads its packs from `directory`. Nothing is loaded until it
 * is needed. Use one engine from one thread at a time. */
kalam_tinyasr *kalam_tinyasr_new(const char *directory);
void kalam_tinyasr_free(kalam_tinyasr *engine);

/* Loads the pack for a language, so the first dictation doesn't wait. */
bool kalam_tinyasr_warm(kalam_tinyasr *engine, const char *language, char *error, size_t error_size);
/* Gives the memory back (about 100 MB); the next use loads it again. */
void kalam_tinyasr_unload(kalam_tinyasr *engine);
/* From any thread: makes a running transcription stop soon and fail, and every
 * later one too. For quitting. */
void kalam_tinyasr_cancel(kalam_tinyasr *engine);

/* Turns 16 kHz mono float audio into text.
 *
 * `language` is a code, or "auto" to detect it among the installed packs.
 * `native_script` writes the English words in Hindi and Marathi speech in
 * Devanagari; otherwise they stay in Latin letters, as Hinglish is typed.
 *
 * Returns UTF-8 text to release with kalam_tinyasr_free_text: "" when nobody
 * spoke, and NULL on an error, with the reason in `error`. */
char *kalam_tinyasr_transcribe(kalam_tinyasr *engine, const char *language, bool native_script,
                               const float *samples, size_t count, char *error, size_t error_size);
void kalam_tinyasr_free_text(char *text);

#ifdef __cplusplus
}
#endif
#endif
