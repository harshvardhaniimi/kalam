#ifndef KALAM_LISTEN_H
#define KALAM_LISTEN_H

#include <stdatomic.h>
#include <stddef.h>

#include "tinyasr.h"
#include "tinylid.h"

/* Turns a finished recording into text.
 *
 * On its own the library returns nothing, or silently leaves out sentences,
 * when a recording is quiet, starts in the middle of a word, or runs long.
 * This prepares the audio and then listens again to every stretch where the
 * voice detector hears speech that gave no words. ../README.md has the
 * measurements.
 *
 * `detector` is tinylid with its voice detector set, `language` one of the
 * pack's own codes. Setting `cancelled` stops the work after the pass it is
 * in, a second or so. Returns UTF-8 text to free(): "" when nobody spoke, and
 * NULL on an error, with the reason in `error`. */
char *kalam_listen(const tinyasr_models *pack, const TinylidModel *detector, const char *language,
                   const float *samples, size_t count, const atomic_bool *cancelled, char *error, size_t error_size);

#endif
