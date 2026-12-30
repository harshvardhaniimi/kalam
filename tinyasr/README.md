# TinyASR in Kalam

[TinyASR](https://huggingface.co/TelegramMessenger/TinyASR) is Telegram's on-device speech recognition: a small library written in Rust, and language packs of 30 to 40 MB each.
Kalam uses it as an offline engine on macOS and Linux.
This folder holds the library, the engine code that both apps share, and the tests.

| Folder | What it is |
| --- | --- |
| `upstream/` | Telegram's library, unmodified |
| `kalam/` | Kalam's engine around it, in C: the list of packs, unpacking, language choice, and listening |
| `macos/` | The library prebuilt for Apple Silicon, so that building the Mac app takes no Rust |
| `tests/` | The engine's tests and two short recordings |

The apps do only three things themselves: they download packs, run the engine away from the interface thread, and show the settings.
Everything about recognition is decided in `kalam/`, once, so both apps give the same text for the same recording.

## Versions and licences

| Part | Version | Licence |
| --- | --- | --- |
| Library | [dkaraush/tinyasr](https://github.com/dkaraush/tinyasr) at [`c2e03f2`](https://github.com/dkaraush/tinyasr/commit/c2e03f26442ab2e4b9e14c3919a85eede2f86d84) | Apache 2.0 |
| Language packs and language detector | [TelegramMessenger/TinyASR](https://huggingface.co/TelegramMessenger/TinyASR) at [`0b8ad96`](https://huggingface.co/TelegramMessenger/TinyASR/tree/0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239) | Apache 2.0 |
| Voice detector | [Silero VAD](https://github.com/snakers4/silero-vad), from the same page | MIT |

**TinyASR was under the GPL until 29 December 2026.**
Kalam is MIT, so don't go back to an earlier commit, and don't use the `tinyasr` 0.1.0 crate from crates.io, which is still the GPL version.

Telegram trained the packs mainly on [YODAS v3](https://huggingface.co/datasets/espnet/yodas3) (CC BY 3.0), a corpus of Creative Commons audio from YouTube.

## How a recording becomes text

The library transcribes clean, well-cut speech accurately.
On recordings as people really make them, it can return nothing at all, or leave out whole sentences, without reporting an error.
`kalam/listen.c` exists to prevent that.

1. **Choose the language.**
   One pass of the library hears one language.
   Under Auto Detect, Telegram's language detector chooses among the languages of the installed packs.
   Marathi and Urdu are left out of that choice, because Hindi is often taken for them: with Urdu in the running, 7.5% of Hindi recordings were labelled Urdu.
   Choosing them under Language still works.
2. **Set the level.**
   A quiet recording is amplified until its speech is at an ordinary level.
   A very faint noise is added too, because the model mishears perfect digital silence.
3. **Cut it into pieces.**
   The library loses speech in long recordings, so it gets pieces of 4 to 12 seconds, each cut at the quietest moment.
4. **Listen again where words are missing.**
   When the voice detector finds speech in a stretch that gave no words, that stretch is heard again with other settings.
   If that fails as well, it is split in two and each half is heard by itself.
5. **Join the pieces.**
   The library starts every pass with a capital letter and marks unfinished sentences with "...".
   Where a sentence continues across a cut, both are removed.

Two things are left out on purpose.
The library's fastest setting (a search of width 1) always gives an answer, but it makes up sentences where nobody spoke.
Its paragraph splitter would put line breaks in the text, and a line break pasted into a chat or a terminal can send the message or run the command.

## How accurate it is

Word error rate is the share of words that come out wrong, counting wrong, missing, and extra words.
Lower is better.

### What the listening code adds

| Speech | TinyASR in Kalam | The library by itself |
| --- | --- | --- |
| Hinglish, 20 continuous recordings of 91 s on average | **11.1%** | 71.8% (it skipped 568 of 1,829 seconds) |
| Hinglish, 400 short clips that start and stop mid-sentence | **17.2%** (1 came back empty) | 34.9% (63 came back empty) |
| Hindi, 20 long recordings | **10.6%** | 12.8% |
| English, 20 long recordings | **3.5%** | 3.5% |
| Hindi, 418 read sentences | **10.9%** | 10.7% |
| English, 647 read sentences | **7.9%** | 8.1% |

On clean, single sentences the library needs no help, and Kalam matches it to within a fraction of a percent.
On continuous speech the difference is most of the text.
Telegram reports 10.4% for Hindi and 7.8% for English on the same read sentences.

### Next to Whisper

The same 100 recordings of each kind, with the same scoring:

| Engine | Download | English | Hindi | Hinglish |
| --- | --- | --- | --- | --- |
| TinyASR in Kalam | 33 MB (English pack), 32 MB (Hindi pack) | **7.6%** | **13.0%** | **19.6%** |
| Whisper Base | 142 MB | 12.9% | 105.6% | 87.4% |
| Whisper Small | 466 MB | 6.1% | 55.0% | 83.1% |
| Whisper Large Turbo | 1.6 GB | 4.6% | 32.8% | 40.5% |

Whisper's figures need two notes.

- On Hinglish it often writes English words in Devanagari ("क्लिक" for "click").
  That counts as wrong here, because people type those words in English letters.
  When a word counts as right in either script, TinyASR gets about 17% wrong and Whisper Large Turbo about 23%.
- Whisper Base writes much of its Hindi in Urdu or English letters and sometimes repeats itself.
  The extra words are how its rate passes 100%.

These 100 Hindi sentences are harder than average: on all 418, TinyASR gets 10.9% wrong.

Plain English also works through the Hindi pack, but less well: 15.0% on 120 read English sentences, against 8.2% with the English pack.
Anyone who dictates mostly in English should add the English pack.

### Speed and memory

- 7 seconds of Hinglish take about 0.3 seconds on an Apple M1, and about 0.5 seconds on a two-core cloud machine.
  Everything runs on the CPU.
- Loading a pack takes about 0.3 seconds more.
  The apps do that ahead of the first dictation.
- The whole Mac app with a pack loaded has a memory footprint of about 90 MB on macOS 15 and 140 MB on macOS 26.

### How this was measured

- English and Hindi sentences: the test sets of [FLEURS](https://huggingface.co/datasets/google/fleurs).
  The long Hindi recordings are the same sentences joined together, with pauses between them.
- Long English: the test-clean set of [LibriSpeech](https://www.openslr.org/12), with the consecutive sentences of a chapter joined back together.
- Hinglish: the blind test of [MUCS 2021](https://www.openslr.org/104), computer science tutorials spoken in Hindi and English.
- Whisper: whisper.cpp with its default settings and the language given.
- Scoring ignores punctuation, upper and lower case, and nothing else.
  Hindi is scored in native script, Hinglish with English words in Latin letters.
- Sarvam AI, Kalam's cloud engine, was not part of these tests.

## Working on it

```sh
tinyasr/build.sh         # the library for this machine, for the Linux app and the tests
tinyasr/test.sh          # the engine's tests; downloads two packs the first time
tinyasr/build-macos.sh   # the prebuilt library for the Mac app
```

`linux/bin/build` calls `build.sh` for you.
The library has no dependencies, so building it needs Rust but no network.

To move to a newer TinyASR:

1. Run `tinyasr/update.py <library commit> <Hugging Face revision>`, with both from about the same day, because the library reads only the pack format it knows.
   It replaces `upstream/`, and the sizes and checksums in `kalam/catalogue.c`.
2. Run `tinyasr/test.sh`.
3. Run `tinyasr/build-macos.sh` and commit what it builds.
   It gives the same bytes on any Mac or Linux machine, and CI checks that they match the source.
4. Update the versions above.

Never edit `upstream/` by hand.
Before changing `listen.c`, measure on real recordings; quiet, cut-off, and long ones are where speech gets lost.

## Credits

TinyASR is made by Telegram.
The two recordings in `tests/` come from the test set of FLEURS (Conneau et al., 2022, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)), converted to 16-bit WAV.
