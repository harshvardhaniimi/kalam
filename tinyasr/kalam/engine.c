#include "kalam_tinyasr.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#endif

#include "listen.h"

struct kalam_tinyasr {
    char *directory;
    TinylidModel *detector;
    tinyasr_models *models;
    const kalam_tinyasr_pack *pack; /* the one `models` came from */
    atomic_bool cancelled;
};

static void set_error(char *error, size_t error_size, const char *message) {
    if (error && error_size)
        snprintf(error, error_size, "%s", message);
}

/* directory/name + suffix, to free(). */
static char *path_to(const char *directory, const char *name, const char *suffix) {
    const size_t size = strlen(directory) + strlen(name) + strlen(suffix) + 2;
    char *path = malloc(size);
    if (path)
        snprintf(path, size, "%s/%s%s", directory, name, suffix);
    return path;
}

/* Whether a space-separated list holds a code. */
static bool lists(const char *codes, const char *code) {
    const size_t length = strlen(code);
    for (const char *at = codes; *at;) {
        const size_t size = strcspn(at, " ");
        if (size == length && !strncmp(at, code, length))
            return true;
        at += size;
        at += *at == ' ';
    }
    return false;
}

/* MARK: files */

bool kalam_tinyasr_unpack(const char *download, const char *directory, const kalam_tinyasr_file *file,
                          char *error, size_t error_size) {
    char *target = path_to(directory, file->name, ""), *part = path_to(directory, file->name, ".part");
    void *buffer = malloc(1 << 16);
    gzFile in = gzopen(download, "rb");
    FILE *out = part ? fopen(part, "wb") : NULL;
    bool done = false;
    if (target && buffer && in && out) {
        uint64_t total = 0;
        int read;
        while ((read = gzread(in, buffer, 1 << 16)) > 0 && fwrite(buffer, 1, (size_t)read, out) == (size_t)read)
            total += (uint64_t)read;
        done = read == 0 && total == file->size;
    }
    if (in)
        gzclose(in);
    if (out)
        done = !fclose(out) && done;
    if (done)
        done = !rename(part, target);
    if (!done) {
        set_error(error, error_size, "the download could not be unpacked");
        if (part)
            unlink(part);
    }
    free(buffer);
    free(part);
    free(target);
    return done;
}

static bool is_whole(const char *directory, const kalam_tinyasr_file *file) {
    char *path = path_to(directory, file->name, "");
    struct stat info;
    const bool whole = path && !stat(path, &info) && (uint64_t)info.st_size == file->size;
    free(path);
    return whole;
}

bool kalam_tinyasr_installed(const char *directory, const kalam_tinyasr_pack *pack) {
    size_t count;
    const kalam_tinyasr_file *shared = kalam_tinyasr_shared_files(&count);
    for (size_t i = 0; i < count; ++i)
        if (!is_whole(directory, &shared[i]))
            return false;
    return is_whole(directory, &pack->file);
}

const kalam_tinyasr_pack *kalam_tinyasr_find(const char *id) {
    size_t count;
    const kalam_tinyasr_pack *packs = kalam_tinyasr_packs(&count);
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(packs[i].id, id))
            return &packs[i];
    return NULL;
}

const kalam_tinyasr_pack *kalam_tinyasr_pack_for(const char *directory, const char *language) {
    size_t count;
    const kalam_tinyasr_pack *packs = kalam_tinyasr_packs(&count), *first = NULL;
    const bool any = !strcmp(language, "auto");
    for (size_t i = 0; i < count; ++i) {
        if (!any && !lists(packs[i].languages, language))
            continue;
        if (kalam_tinyasr_installed(directory, &packs[i]))
            return &packs[i];
        if (!first)
            first = &packs[i];
    }
    return first;
}

/* MARK: engine */

kalam_tinyasr *kalam_tinyasr_new(const char *directory) {
    kalam_tinyasr *engine = calloc(1, sizeof *engine);
    if (engine && !(engine->directory = strdup(directory))) {
        free(engine);
        return NULL;
    }
    return engine;
}

void kalam_tinyasr_unload(kalam_tinyasr *engine) {
    tinyasr_free(engine->models);
    tinylid_free(engine->detector);
    engine->models = NULL;
    engine->detector = NULL;
    engine->pack = NULL;
}

void kalam_tinyasr_free(kalam_tinyasr *engine) {
    if (!engine)
        return;
    kalam_tinyasr_unload(engine);
    free(engine->directory);
    free(engine);
}

void kalam_tinyasr_cancel(kalam_tinyasr *engine) {
    atomic_store(&engine->cancelled, true);
}

void kalam_tinyasr_free_text(char *text) {
    free(text);
}

/* The fast cores: the steps of a pass wait for their slowest part, so slower
 * cores hold the others up. More than four gain nothing. */
static uint32_t thread_count(void) {
    int cores = 0;
#ifdef __APPLE__
    size_t size = sizeof cores;
    if (sysctlbyname("hw.perflevel0.physicalcpu", &cores, &size, NULL, 0))
        cores = 0;
#endif
    if (cores < 1)
        cores = (int)(sysconf(_SC_NPROCESSORS_ONLN) / 2);
    return (uint32_t)(cores < 1 ? 1 : cores > 4 ? 4 : cores);
}

static uint8_t *read_file(const char *path, size_t *size) {
    FILE *file = path ? fopen(path, "rb") : NULL;
    struct stat info;
    if (!file || fstat(fileno(file), &info) || info.st_size <= 0) {
        if (file)
            fclose(file);
        return NULL;
    }
    *size = (size_t)info.st_size;
    uint8_t *bytes = malloc(*size);
    if (bytes && fread(bytes, 1, *size, file) != *size) {
        free(bytes);
        bytes = NULL;
    }
    fclose(file);
    return bytes;
}

static bool load_detector(kalam_tinyasr *engine) {
    if (engine->detector)
        return true;
    char *voice_path = path_to(engine->directory, "silero_vad.onnx", "");
    char *language_path = path_to(engine->directory, "tinylid.bin", "");
    size_t voice_size = 0, language_size = 0;
    uint8_t *voice = read_file(voice_path, &voice_size), *language = read_file(language_path, &language_size);
    if (voice && language && (engine->detector = tinylid_load(language, language_size))) {
        tinylid_set_threads(engine->detector, thread_count());
        if (tinylid_set_vad(engine->detector, voice, voice_size)) {
            tinylid_free(engine->detector);
            engine->detector = NULL;
        }
    }
    free(voice);
    free(language);
    free(voice_path);
    free(language_path);
    return engine->detector != NULL;
}

/* Loads the installed pack for a language, unless it is loaded already. */
static bool load_pack(kalam_tinyasr *engine, const char *language, char *error, size_t error_size) {
    const kalam_tinyasr_pack *pack = kalam_tinyasr_pack_for(engine->directory, language);
    if (!pack || !kalam_tinyasr_installed(engine->directory, pack)) {
        set_error(error, error_size, "no language pack is installed for this language");
        return false;
    }
    if (engine->models && engine->pack == pack)
        return true;
    tinyasr_free(engine->models);
    engine->models = NULL;
    engine->pack = NULL;
    char *voice_path = path_to(engine->directory, "silero_vad.onnx", "");
    char *pack_path = path_to(engine->directory, pack->file.name, "");
    if (voice_path && pack_path)
        engine->models = tinyasr_load_file(pack_path, voice_path, error, error_size);
    free(voice_path);
    free(pack_path);
    if (!engine->models)
        return false;
    tinyasr_set_threads(engine->models, thread_count());
    engine->pack = pack;
    return true;
}

/* The languages Auto Detect may choose from the installed packs, separated by
 * commas, to free(). Hindi's near twins stay out: spoken Urdu sounds like
 * Hindi, and a wrong guess writes the wrong script. */
static char *candidates(const char *directory, bool *several) {
    size_t count, size = 1, length = 0;
    const kalam_tinyasr_pack *packs = kalam_tinyasr_packs(&count);
    for (size_t i = 0; i < count; ++i)
        size += strlen(packs[i].detected) + 1;
    char *list = calloc(size, 1);
    for (size_t i = 0; list && i < count; ++i)
        if (*packs[i].detected && kalam_tinyasr_installed(directory, &packs[i]))
            length += (size_t)snprintf(list + length, size - length, "%s%s", length ? " " : "", packs[i].detected);
    for (char *at = list; at && *at; ++at)
        if (*at == ' ')
            *at = ',';
    *several = list && strchr(list, ',');
    return list;
}

bool kalam_tinyasr_warm(kalam_tinyasr *engine, const char *language, char *error, size_t error_size) {
    if (!load_pack(engine, language, error, error_size))
        return false;
    if (load_detector(engine))
        return true;
    set_error(error, error_size, "the voice detector could not be read");
    return false;
}

char *kalam_tinyasr_transcribe(kalam_tinyasr *engine, const char *language, bool native_script,
                               const float *samples, size_t count, char *error, size_t error_size) {
    if (!load_detector(engine)) {
        set_error(error, error_size, "the voice detector could not be read");
        return NULL;
    }

    char spoken[32];
    snprintf(spoken, sizeof spoken, "%s", language);
    if (!strcmp(language, "auto")) {
        bool several = false;
        char *list = candidates(engine->directory, &several);
        spoken[0] = 0;
        /* The first half minute of speech settles it. */
        if (several)
            tinylid_detect(engine->detector, samples, count < 960000 ? count : 960000, list, spoken, sizeof spoken, NULL);
        if (!spoken[0] && list)
            snprintf(spoken, sizeof spoken, "%.*s", (int)strcspn(list, ","), list);
        free(list);
    }
    if (!load_pack(engine, spoken, error, error_size))
        return NULL;

    if (native_script && (!strcmp(spoken, "hi") || !strcmp(spoken, "mr")))
        strcat(spoken, "-Deva");
    return kalam_listen(engine->models, engine->detector, spoken, samples, count, &engine->cancelled, error, error_size);
}
