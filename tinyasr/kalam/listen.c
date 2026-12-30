#include "listen.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    sample_rate = 16000,
    frame_size = 480, /* 30 ms, for measuring loudness */
    pause_size = 8 * frame_size, /* 240 ms, the pause to cut in */
};

/* A recording is heard in pieces about this long, in seconds, each cut in a
 * pause. Longer ones are where the library starts to drop speech. */
static const double shortest_piece = 4.0, longest_piece = 12.0;
/* A stretch without words that is longer than this is listened to again when
 * the voice detector finds this much speech in it (its count includes 0.2 s
 * around each burst). */
static const double longest_trusted_gap = 1.5, least_missed_speech = 0.6;

/* The library's search sometimes settles on an empty answer although there is
 * speech. With a little less room around it, or a wider search, the same
 * audio often comes out. A search of width 1 always answers, but where it
 * hears nothing it makes a sentence up, so it is not among these. */
typedef struct {
    double room; /* seconds of quiet added on both sides */
    uint32_t width;
} attempt;
static const attempt attempts[] = {{0.5, 4}, {0.3, 4}, {0.5, 8}};
enum { attempt_count = sizeof attempts / sizeof *attempts };
/* When none of them hears anything, the two halves by themselves often work,
 * as long as each is not too short to make sense of, in seconds. */
static const double shortest_half = 1.5;

typedef struct {
    char *text;
    double start, end; /* seconds in the recording */
    bool joined;       /* written without a space before it (Chinese, Khmer) */
    bool opening;      /* the first word of a pass */
} word;

typedef struct {
    word *items;
    size_t count, capacity;
    bool out_of_memory;
} word_list;

static void add_word(word_list *list, word item) {
    if (list->count == list->capacity) {
        const size_t capacity = list->capacity ? list->capacity * 2 : 64;
        word *items = realloc(list->items, capacity * sizeof(word));
        if (!items) {
            list->out_of_memory = true;
            free(item.text);
            return;
        }
        list->items = items;
        list->capacity = capacity;
    }
    list->items[list->count++] = item;
}

static void free_words(word_list *list) {
    for (size_t i = 0; i < list->count; ++i)
        free(list->items[i].text);
    free(list->items);
    *list = (word_list){0};
}

/* MARK: characters and numbers
 *
 * The C library's own functions follow the system's language. Where decimals
 * have a comma, strtod reads "1.24" as 1. */

static bool is_digit(char c) { return c >= '0' && c <= '9'; }
static bool is_upper(char c) { return c >= 'A' && c <= 'Z'; }
static bool is_lower(char c) { return c >= 'a' && c <= 'z'; }

/* Reads a number as the library writes it, "1.24", and returns the position
 * after it. */
static const char *read_number(const char *text, double *out) {
    const bool negative = *text == '-';
    double value = 0, place = 1;
    for (text += negative; is_digit(*text); ++text)
        value = value * 10 + (*text - '0');
    if (*text == '.')
        for (++text; is_digit(*text); ++text)
            value += (*text - '0') * (place /= 10);
    *out = negative ? -value : value;
    return text;
}

/* MARK: the library's JSON */

/* Copies a JSON string (json is just past its opening quote) and returns the
 * position after the closing quote. */
static const char *read_string(const char *json, char **out) {
    const char *end = json;
    while (*end && *end != '"')
        end += *end == '\\' && end[1] ? 2 : 1;
    char *text = malloc((size_t)(end - json) + 1);
    size_t length = 0;
    for (const char *at = json; text && at < end; ++at) {
        if (*at != '\\') {
            text[length++] = *at;
            continue;
        }
        ++at;
        if (*at == 'u')
            at += 4; /* only control characters are written this way */
        else
            text[length++] = *at == 'n' ? ' ' : *at;
    }
    if (text)
        text[length] = 0;
    *out = text;
    return *end ? end + 1 : end;
}

/* Adds the words of one result, [{"text":"Hello,","start":0.52,"end":0.90},
 * ...], with their times moved by `offset`. */
static void read_words(const char *json, double offset, word_list *list) {
    static const char text_key[] = "{\"text\":\"", start_key[] = ",\"start\":", end_key[] = ",\"end\":";
    while ((json = strstr(json, text_key))) {
        word item = {0};
        json = read_string(json + sizeof text_key - 1, &item.text);
        if (!item.text) {
            list->out_of_memory = true;
            return;
        }
        if (!strncmp(json, start_key, sizeof start_key - 1)) {
            json = read_number(json + sizeof start_key - 1, &item.start);
            item.start += offset;
        }
        if (!strncmp(json, end_key, sizeof end_key - 1)) {
            json = read_number(json + sizeof end_key - 1, &item.end);
            item.end += offset;
        }
        item.joined = !strncmp(json, ",\"join\":true", 12);
        add_word(list, item);
    }
}

/* MARK: audio */

static float frame_level(const float *samples) {
    double sum = 0;
    for (size_t i = 0; i < frame_size; ++i)
        sum += (double)samples[i] * samples[i];
    return (float)sqrt(sum / frame_size);
}

/* How loud the speech is: the tenth loudest 30 ms. The very loudest would be
 * a key click as often as a voice. */
static float loudness(const float *samples, size_t count) {
    float top[10] = {0};
    const size_t frames = count / frame_size;
    for (size_t i = 0; i < frames; ++i) {
        float level = frame_level(samples + i * frame_size);
        for (size_t k = 0; k < 10; ++k) {
            if (level > top[k]) {
                const float lower = top[k];
                top[k] = level;
                level = lower;
            }
        }
    }
    return frames ? top[frames < 10 ? frames - 1 : 9] : 0;
}

/* Brings a quiet recording up to an ordinary speaking level. A loud one is
 * left alone. */
static float gain_for(float level) {
    const float target = 0.15f, most = 100.0f;
    if (level <= 0 || level >= target)
        return 1;
    return target / level < most ? target / level : most;
}

/* The best place to cut between two positions: the middle of the quietest
 * 240 ms. */
static size_t quietest_point(const float *samples, size_t from, size_t to) {
    size_t best = to;
    float quietest = INFINITY;
    for (size_t at = from; at + pause_size <= to; at += frame_size) {
        float energy = 0;
        for (size_t i = 0; i < pause_size; i += frame_size) {
            const float level = frame_level(samples + at + i);
            energy += level * level;
        }
        if (energy < quietest) {
            quietest = energy;
            best = at + pause_size / 2;
        }
    }
    return best;
}

/* How long a piece to take from the front of these samples. */
static size_t piece_length(const float *samples, size_t count) {
    const size_t least = (size_t)(shortest_piece * sample_rate), most = (size_t)(longest_piece * sample_rate);
    return count <= most ? count : quietest_point(samples, least, most);
}

/* Seconds of speech the voice detector hears. */
static double speech_in(const TinylidModel *detector, const float *samples, size_t count) {
    float *speech = malloc((count ? count : 1) * sizeof(float));
    if (!speech)
        return 0;
    const int64_t heard = tinylid_speech(detector, samples, count, speech);
    free(speech);
    return heard > 0 ? (double)heard / sample_rate : 0;
}

/* MARK: recognition */

typedef struct {
    const tinyasr_models *pack;
    const TinylidModel *detector;
    const char *language;
    const float *samples; /* the whole recording */
    const atomic_bool *cancelled;
} listener;

/* One pass over the samples from..to. Adds the words, timed within the
 * recording. */
static void listen(const listener *by, size_t from, size_t to, float gain, attempt how, word_list *words) {
    if (atomic_load(by->cancelled))
        return;
    tinyasr_file *file = tinyasr_file_new(by->pack, by->language, how.width, NULL, 0);
    const size_t room = (size_t)(how.room * sample_rate), total = to - from + 2 * room, first = words->count;
    float *audio = malloc(total * sizeof(float));
    if (!file || !audio) {
        words->out_of_memory = true;
        free(audio);
        tinyasr_file_free(file);
        return;
    }
    uint32_t noise = 1;
    for (size_t i = 0; i < total; ++i) {
        float value = i >= room && i - room < to - from ? by->samples[from + i - room] * gain : 0;
        value = value > 1 ? 1 : value < -1 ? -1 : value;
        /* A noise floor at -60 dB: the model was trained on real rooms and
         * mishears perfect digital silence. */
        noise = noise * 1103515245u + 12345u;
        audio[i] = value + 0.001f * ((float)((noise >> 16) & 0x7fff) / 16384.0f - 1.0f);
    }
    tinyasr_file_push(file, audio, total);
    tinyasr_file_finish(file);
    free(audio);
    const char *json;
    while ((json = tinyasr_file_next(file)))
        read_words(json, ((double)from - (double)room) / sample_rate, words);
    tinyasr_file_free(file);

    if (words->count == first)
        return;
    words->items[first].opening = true;
    /* The library marks speech that stops mid-sentence with "...", which
     * nobody dictated. */
    char *last = words->items[words->count - 1].text;
    const size_t length = strlen(last);
    if (length >= 3 && !strcmp(last + length - 3, "..."))
        last[length - 3] = 0;
}

/* Listens to a piece, and again to every stretch of it that holds speech but
 * gave no words: in the other ways first, then half by half. */
static void listen_closely(const listener *by, size_t from, size_t to, float gain, word_list *words) {
    word_list heard = {0};
    listen(by, from, to, gain, attempts[0], &heard);
    size_t reached = from;
    for (size_t i = 0; i <= heard.count; ++i) {
        size_t next = to;
        if (i < heard.count) {
            const double start = heard.items[i].start * sample_rate;
            next = start <= (double)reached ? reached : start < (double)to ? (size_t)start : to;
        }
        if ((!heard.count || next - reached > (size_t)(longest_trusted_gap * sample_rate))
            && speech_in(by->detector, by->samples + reached, next - reached) >= least_missed_speech) {
            /* The first attempt is new only for a part of the piece. */
            const size_t before = words->count;
            for (size_t k = heard.count ? 0 : 1; k < attempt_count && words->count == before; ++k)
                listen(by, reached, next, gain, attempts[k], words);
            const size_t half = (size_t)(shortest_half * sample_rate);
            if (words->count == before && next - reached >= 2 * half + pause_size) {
                const size_t middle = quietest_point(by->samples, reached + half, next - half);
                listen_closely(by, reached, middle, gain, words);
                listen_closely(by, middle, next, gain, words);
            }
        }
        if (i < heard.count) {
            const double end = heard.items[i].end * sample_rate;
            if (end > (double)reached)
                reached = end < (double)to ? (size_t)end : to;
            add_word(words, heard.items[i]);
            heard.items[i].text = NULL; /* now owned by `words` */
        }
    }
    words->out_of_memory |= heard.out_of_memory;
    free_words(&heard);
}

/* MARK: text */

/* Whether a word leaves its sentence open: it ends in a letter, a digit, or a
 * comma, in any script. */
static bool leaves_open(const char *text) {
    static const char danda[] = "\xe0\xa5\xa4";
    const size_t length = strlen(text);
    if (!length || (length >= 3 && !strcmp(text + length - 3, danda)))
        return false;
    const char last = text[length - 1];
    return (unsigned char)last >= 0x80 || is_digit(last) || is_upper(last) || is_lower(last) || last == ',';
}

/* The library begins every pass with a capital. Where the pass goes on with a
 * sentence, take it back, except in "I", acronyms, and German, whose nouns
 * have one. */
static void continue_sentence(const char *language, char *text) {
    if (is_upper(text[0]) && strcmp(language, "de") && (is_lower(text[1]) || (text[0] == 'A' && !text[1])))
        text[0] = (char)(text[0] - 'A' + 'a');
}

static char *write_out(const word_list *list, const char *language) {
    size_t size = 1;
    for (size_t i = 0; i < list->count; ++i)
        size += strlen(list->items[i].text) + 1;
    char *text = malloc(size), *at = text;
    if (!text)
        return NULL;
    for (size_t i = 0; i < list->count; ++i) {
        const word *item = &list->items[i];
        const size_t length = strlen(item->text);
        if (!length)
            continue;
        if (i && item->opening && leaves_open(list->items[i - 1].text))
            continue_sentence(language, item->text);
        if (at != text && !item->joined)
            *at++ = ' ';
        memcpy(at, item->text, length);
        at += length;
    }
    *at = 0;
    return text;
}

char *kalam_listen(const tinyasr_models *pack, const TinylidModel *detector, const char *language,
                   const float *samples, size_t count, const atomic_bool *cancelled, char *error, size_t error_size) {
    /* Says what is wrong with the language, if anything, before the work. */
    tinyasr_file *probe = tinyasr_file_new(pack, language, attempts[0].width, error, error_size);
    if (!probe)
        return NULL;
    tinyasr_file_free(probe);

    const listener by = {pack, detector, language, samples, cancelled};
    const float gain = gain_for(loudness(samples, count));
    word_list words = {0};
    for (size_t from = 0; from < count && !words.out_of_memory && !atomic_load(cancelled);) {
        const size_t to = from + piece_length(samples + from, count - from);
        /* A quieter stretch gets a little more, but a pause is not blown up
         * into noise. */
        const float wanted = gain_for(loudness(samples + from, to - from));
        listen_closely(&by, from, to, wanted < gain * 4 ? wanted : gain * 4, &words);
        from = to;
    }

    const bool stopped = atomic_load(cancelled);
    char *text = stopped || words.out_of_memory ? NULL : write_out(&words, language);
    if (!text && error && error_size)
        snprintf(error, error_size, stopped ? "cancelled" : "out of memory");
    free_words(&words);
    return text;
}
