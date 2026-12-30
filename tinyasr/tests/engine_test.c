/* Tests of the engine both Kalam apps share. test.sh builds and runs them.
 *
 *     engine_test                      what needs no language pack
 *     engine_test <packs> <clips>      also transcribes real speech
 *     engine_test --files <id>...      lists what those packs need downloaded
 *     engine_test --unpack <download> <packs> <name> */
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#include "kalam_tinyasr.h"

static int failures;

static void check(bool passed, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    printf("%s  ", passed ? "PASS" : "FAIL");
    vprintf(format, arguments);
    printf("\n");
    va_end(arguments);
    failures += !passed;
}

/* MARK: catalogue and files */

static bool each_in(const char *codes, const char *all) {
    char list[256], padded[256], code[64];
    snprintf(list, sizeof list, "%s", codes);
    snprintf(padded, sizeof padded, " %s ", all);
    for (char *at = strtok(list, " "); at; at = strtok(NULL, " ")) {
        snprintf(code, sizeof code, " %s ", at);
        if (!strstr(padded, code))
            return false;
    }
    return true;
}

static void test_catalogue(void) {
    size_t count;
    const kalam_tinyasr_pack *packs = kalam_tinyasr_packs(&count);
    bool sound = count > 30;
    for (size_t i = 0; i < count; ++i) {
        const kalam_tinyasr_pack *pack = &packs[i];
        char name[128];
        snprintf(name, sizeof name, "%s.tzf", pack->id);
        const bool good = kalam_tinyasr_find(pack->id) == pack && !strcmp(pack->file.name, name) && *pack->name
            && strlen(pack->file.sha256) == 64 && strspn(pack->file.sha256, "0123456789abcdef") == 64
            && pack->file.size > pack->file.download_size && pack->file.download_size > 25000000
            && each_in(pack->detected, pack->languages);
        if (!good)
            printf("      the entry for %s is wrong\n", pack->id);
        sound = sound && good;
    }
    check(sound, "every pack in the catalogue is complete");
    check(!kalam_tinyasr_find("nowhere"), "an unknown pack is not found");
}

static void path_in(char path[1024], const char *directory, const char *name) {
    snprintf(path, 1024, "%s/%s", directory, name);
}

static void write_sized(const char *directory, const char *name, uint64_t size) {
    char path[1024];
    path_in(path, directory, name);
    FILE *file = fopen(path, "wb");
    if (file && size) {
        fseek(file, (long)size - 1, SEEK_SET);
        fputc(0, file);
    }
    if (file)
        fclose(file);
}

static void remove_file(const char *directory, const char *name) {
    char path[1024];
    path_in(path, directory, name);
    unlink(path);
}

static void test_choosing_a_pack(const char *scratch) {
    size_t count;
    const kalam_tinyasr_file *shared = kalam_tinyasr_shared_files(&count);
    const kalam_tinyasr_pack *hindi = kalam_tinyasr_find("hi-mr-ur"), *spanish = kalam_tinyasr_find("en-es-it-pt");
    check(kalam_tinyasr_pack_for(scratch, "auto") == hindi, "the Hindi pack is suggested first");
    check(kalam_tinyasr_pack_for(scratch, "ur") == hindi, "Urdu comes from the Hindi pack");
    check(!strcmp(kalam_tinyasr_pack_for(scratch, "en")->id, "en-ru-uk"), "the best English pack is suggested");
    check(!kalam_tinyasr_pack_for(scratch, "ca"), "a language no pack has gives none");

    write_sized(scratch, spanish->file.name, spanish->file.size);
    check(!kalam_tinyasr_installed(scratch, spanish), "a pack without the voice detector is not installed");
    for (size_t i = 0; i < count; ++i)
        write_sized(scratch, shared[i].name, shared[i].size);
    check(kalam_tinyasr_installed(scratch, spanish), "a pack with it is");
    check(kalam_tinyasr_pack_for(scratch, "en") == spanish, "an installed pack wins over a better one");
    write_sized(scratch, spanish->file.name, spanish->file.size - 1);
    check(!kalam_tinyasr_installed(scratch, spanish), "a pack cut short is not installed");

    char error[256] = "";
    kalam_tinyasr *engine = kalam_tinyasr_new(scratch);
    check(!kalam_tinyasr_warm(engine, "hi", error, sizeof error) && *error, "a missing pack is an error: %s", error);
    /* The right sizes, but no model inside. */
    write_sized(scratch, spanish->file.name, spanish->file.size);
    check(!kalam_tinyasr_warm(engine, "es", error, sizeof error) && *error, "a damaged pack is too: %s", error);
    const float silence[1600] = {0};
    char *text = kalam_tinyasr_transcribe(engine, "es", false, silence, 1600, error, sizeof error);
    check(!text && *error, "and transcribing with it fails cleanly: %s", error);
    kalam_tinyasr_free(engine);

    remove_file(scratch, spanish->file.name);
    for (size_t i = 0; i < count; ++i)
        remove_file(scratch, shared[i].name);
}

static void test_unpacking(const char *scratch) {
    char download[1024], target[1024], part[1024], error[256] = "";
    path_in(download, scratch, "sample.gz");
    path_in(target, scratch, "sample");
    path_in(part, scratch, "sample.part");
    static char bytes[200000];
    for (size_t i = 0; i < sizeof bytes; ++i)
        bytes[i] = (char)(i * 31 >> 3);
    gzFile file = gzopen(download, "wb");
    gzwrite(file, bytes, sizeof bytes);
    gzclose(file);

    kalam_tinyasr_file wanted = {"sample", 0, sizeof bytes, ""};
    struct stat info;
    check(kalam_tinyasr_unpack(download, scratch, &wanted, error, sizeof error) && !stat(target, &info)
              && info.st_size == sizeof bytes, "a download unpacks");
    unlink(target);
    wanted.size += 1;
    check(!kalam_tinyasr_unpack(download, scratch, &wanted, error, sizeof error) && access(target, F_OK)
              && access(part, F_OK), "one of the wrong size leaves nothing behind");
    wanted.size -= 1;
    stat(download, &info);
    check(!truncate(download, info.st_size / 2)
              && !kalam_tinyasr_unpack(download, scratch, &wanted, error, sizeof error) && access(target, F_OK),
          "nor does one cut short");
    unlink(download);
}

/* MARK: speech */

typedef struct {
    float *samples;
    size_t count;
} recording;

/* The 16-bit mono clips beside this file. */
static recording read_clip(const char *directory, const char *name) {
    char path[1024];
    path_in(path, directory, name);
    FILE *file = fopen(path, "rb");
    if (!file) {
        printf("FAIL  %s is missing\n", path);
        exit(1);
    }
    fseek(file, 0, SEEK_END);
    const size_t count = ((size_t)ftell(file) - 44) / 2;
    fseek(file, 44, SEEK_SET);
    int16_t *raw = malloc(count * 2);
    recording clip = {malloc(count * sizeof(float)), fread(raw, 2, count, file)};
    for (size_t i = 0; i < clip.count; ++i)
        clip.samples[i] = raw[i] / 32768.0f;
    free(raw);
    fclose(file);
    return clip;
}

static void expect(kalam_tinyasr *engine, const char *what, const char *language, bool native, recording clip,
                   const char *const *phrases, const char *forbidden) {
    char error[256] = "";
    char *text = kalam_tinyasr_transcribe(engine, language, native, clip.samples, clip.count, error, sizeof error);
    bool right = text != NULL;
    for (; right && *phrases; ++phrases)
        right = strstr(text, *phrases) != NULL;
    if (right && forbidden)
        right = !strstr(text, forbidden);
    check(right, "%s: \"%s\"", what, text ? text : error);
    kalam_tinyasr_free_text(text);
}

static void expect_nothing(kalam_tinyasr *engine, const char *what, recording clip) {
    char error[256] = "";
    char *text = kalam_tinyasr_transcribe(engine, "hi", false, clip.samples, clip.count, error, sizeof error);
    check(text && !*text, "%s gives no words: \"%s\"", what, text ? text : error);
    kalam_tinyasr_free_text(text);
}

static float noise(void) {
    static uint32_t state = 7;
    state = state * 1103515245u + 12345u;
    return (float)((state >> 16) & 0x7fff) / 16384.0f - 1.0f;
}

static void test_speech(const char *packs, const char *clips) {
    kalam_tinyasr *engine = kalam_tinyasr_new(packs);
    recording hinglish = read_clip(clips, "hinglish.wav"), english = read_clip(clips, "english.wav");
    char error[256] = "";
    check(kalam_tinyasr_warm(engine, "auto", error, sizeof error), "the packs load %s", error);

    expect(engine, "Hinglish", "hi", false, hinglish,
           (const char *const[]){"device", "action", "movement control", "अनुमति", NULL}, NULL);
    expect(engine, "native script", "hi", true, hinglish,
           (const char *const[]){"डिवाइस", "कंट्रोल", "अनुमति", NULL}, "device");
    expect(engine, "English", "en", false, english, (const char *const[]){"injured were police officers.", NULL}, NULL);
    expect(engine, "Hinglish, detected", "auto", false, hinglish, (const char *const[]){"device", "अनुमति", NULL}, NULL);
    expect(engine, "English, detected", "auto", false, english, (const char *const[]){"police officers", NULL}, NULL);
    expect(engine, "English through the Hindi pack", "hi", false, english,
           (const char *const[]){"police officers", NULL}, NULL);

    /* The Linux app runs in the system's locale. */
    static const char *const with_a_comma[] = {"de_DE.UTF-8", "fr_FR.UTF-8", "es_ES.UTF-8", "ru_RU.UTF-8"};
    const char *comma = NULL;
    for (size_t i = 0; !comma && i < sizeof with_a_comma / sizeof *with_a_comma; ++i)
        comma = setlocale(LC_ALL, with_a_comma[i]);
    if (comma) {
        char *plain = kalam_tinyasr_transcribe(engine, "hi", false, hinglish.samples, hinglish.count, error, sizeof error);
        setlocale(LC_ALL, "C");
        char *same = kalam_tinyasr_transcribe(engine, "hi", false, hinglish.samples, hinglish.count, error, sizeof error);
        check(plain && same && !strcmp(plain, same), "a locale that writes 1,5 changes nothing: \"%s\"", plain ? plain : error);
        kalam_tinyasr_free_text(plain);
        kalam_tinyasr_free_text(same);
    } else {
        printf("SKIP  no locale here writes 1,5\n");
    }

    /* Audio on which the library alone gives nothing or drops sentences. */
    recording quiet = {malloc(hinglish.count * sizeof(float)), hinglish.count};
    for (size_t i = 0; i < quiet.count; ++i)
        quiet.samples[i] = roundf(hinglish.samples[i] * 0.01f * 32768) / 32768;
    expect(engine, "a very quiet microphone", "hi", false, quiet, (const char *const[]){"control", "अनुमति", NULL}, NULL);

    const recording late = {hinglish.samples + 32000, hinglish.count - 32000};
    expect(engine, "starting in the middle", "hi", false, late, (const char *const[]){"अनुमति", NULL}, NULL);
    const recording later = {hinglish.samples + 52800, hinglish.count - 52800};
    expect(engine, "a stretch that only its two halves give", "hi", false, later,
           (const char *const[]){"action", "अनुमति", NULL}, NULL);

    const size_t step = hinglish.count + 16000;
    recording five = {calloc(5 * step, sizeof(float)), 5 * step};
    for (size_t i = 0; i < 5; ++i)
        memcpy(five.samples + i * step, hinglish.samples, hinglish.count * sizeof(float));
    char *text = kalam_tinyasr_transcribe(engine, "hi", false, five.samples, five.count, error, sizeof error);
    int heard = 0;
    for (const char *at = text; at && (at = strstr(at, "अनुमति")); ++at)
        ++heard;
    check(heard == 5, "a sentence said five times is written %d times", heard);
    kalam_tinyasr_free_text(text);

    /* Silence and noise must never turn into words at someone's cursor. */
    recording still = {calloc(160000, sizeof(float)), 160000};
    expect_nothing(engine, "silence", still);
    for (size_t i = 0; i < still.count; ++i)
        still.samples[i] = 0.02f * noise();
    expect_nothing(engine, "a noisy room", still);
    memset(still.samples, 0, still.count * sizeof(float));
    for (size_t press = 0; press < 12; ++press)
        for (size_t i = 0; i < 200; ++i)
            still.samples[press * 13000 + i] = 0.6f * expf(-(float)i / 40) * noise();
    expect_nothing(engine, "typing", still);
    expect_nothing(engine, "an empty recording", (recording){still.samples, 0});
    expect_nothing(engine, "a tenth of a second", (recording){hinglish.samples, 1600});

    free(quiet.samples);
    free(five.samples);
    free(still.samples);
    free(hinglish.samples);
    free(english.samples);
    kalam_tinyasr_free(engine);
}

/* MARK: test.sh's helpers */

static const kalam_tinyasr_file *file_named(const char *name) {
    size_t count;
    const kalam_tinyasr_file *shared = kalam_tinyasr_shared_files(&count);
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(shared[i].name, name))
            return &shared[i];
    const kalam_tinyasr_pack *packs = kalam_tinyasr_packs(&count);
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(packs[i].file.name, name))
            return &packs[i].file;
    return NULL;
}

static void print_file(const kalam_tinyasr_file *file) {
    printf("%s %s%s.gz %s\n", file->name, kalam_tinyasr_source, file->name, file->sha256);
}

int main(int count, char **arguments) {
    if (count > 2 && !strcmp(arguments[1], "--files")) {
        size_t shared_count;
        const kalam_tinyasr_file *shared = kalam_tinyasr_shared_files(&shared_count);
        for (size_t i = 0; i < shared_count; ++i)
            print_file(&shared[i]);
        for (int i = 2; i < count; ++i)
            print_file(&kalam_tinyasr_find(arguments[i])->file);
        return 0;
    }
    if (count == 5 && !strcmp(arguments[1], "--unpack")) {
        const kalam_tinyasr_file *file = file_named(arguments[4]);
        char error[256] = "it is not in the catalogue";
        if (file && kalam_tinyasr_unpack(arguments[2], arguments[3], file, error, sizeof error))
            return 0;
        fprintf(stderr, "%s: %s\n", arguments[4], error);
        return 1;
    }

    char scratch[] = "/tmp/kalam-tinyasr-XXXXXX";
    if (!mkdtemp(scratch))
        return 1;
    test_catalogue();
    test_choosing_a_pack(scratch);
    test_unpacking(scratch);
    if (count == 3)
        test_speech(arguments[1], arguments[2]);
    check(!rmdir(scratch), "nothing is left behind");
    printf("%s\n", failures ? "Some tests failed." : "All tests passed.");
    return failures != 0;
}
