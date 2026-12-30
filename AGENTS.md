# AGENTS.md

Guidance for AI coding agents working in this repository.

## Project Overview

Kalam is a speech-to-text dictation app for Hindi + English with two implementations in one repository:

- **macOS** — a native Swift menu bar app at the repository root (`Sources/`, `Package.swift`, the build and install scripts). Everything in this file up to "TinyASR" describes it.
- **Linux** — a Qt Quick/C++ app for Omarchy in `linux/`. See "Linux port" at the end and `linux/README.md`.

Shared, platform-neutral material lives in `docs/` (the site, served from `main`; screenshots in `docs/assets/screenshots/macos/` and `.../linux/`) and in `tinyasr/` (the TinyASR engine both apps link; see "TinyASR" below).
`install.sh` and `uninstall.sh` must stay at the root: installed copies and the site fetch them by that URL.

The macOS app has three transcription engines, selectable in Settings:

- **Local Whisper** via WhisperKit (CoreML) — offline, private. For Hindi use the Large Turbo model (`openai_whisper-large-v3-v20240930`); tiny/base/small are effectively English-only.
- **TinyASR** by Telegram: offline and private. One 32 MB language pack covers Hindi, English, and Hinglish, and there are packs for 74 languages in all.
- **Sarvam AI** (cloud, `saaras:v3` via REST) — substantially better for Hindi/Hinglish (~half the WER of Whisper large-v3 on spontaneous Hindi). Needs an API key from dashboard.sarvam.ai; recordings are chunked to ≤25 s per request. On any failure it falls back to TinyASR when a pack covers the language, otherwise to local Whisper.

## Build Commands

```bash
# Build standalone .app bundle (recommended)
./build-app.sh [version]

# Run the app bundle
open Kalam.app

# Build from command line (debug)
swift build

# Run the tests (KALAM_FULL_TESTS=1 also downloads a language pack and transcribes real speech)
swift test

# Build App Store variant (sandbox-compatible, no global hotkey/text insertion)
./build-appstore.sh
```

## Code Signing — IMPORTANT

Builds MUST be signed with the stable identity **"Kalam Dev Signing"** (login keychain); `build-app.sh` auto-detects it.
Never knowingly ship an ad-hoc build: macOS TCC ties Accessibility/Microphone grants to the signature, and ad-hoc signatures change every build, silently breaking paste-at-cursor.
Setup/recovery instructions: `signing/README.md`.

## Architecture

### App Entry Point
- `KalamApp.swift` — `AppDelegate` creates the menu bar status item and popover. Menu bar app (LSUIElement=true), no Dock icon.

### Central State
- `AppState.swift` — Singleton (`AppState.shared`). Coordinates services, holds published UI state, routes transcription through the selected engine (`performTranscription`). All user settings (model, language, engine, Sarvam key/mode, hotkey) persist to UserDefaults via didSet.

### Services (Sources/Kalam/Services/)
- `AudioCaptureService` — AVAudioEngine capture. Samples are accumulated **synchronously on the render thread** (SampleAccumulator, lock-guarded) — never hop actors in the tap callback, that loses the recording tail. Captures at the device's real sample rate and resamples to 16 kHz with AVAudioConverter at stop. Fires `onRecordingInterrupted` on AVAudioEngineConfigurationChange (device switch mid-recording).
- `AudioFileLoader` — validates dropped audio/media URLs and decodes, downmixes, and resamples them to 16 kHz mono for every engine. Dedicated audio uses AVAudioFile; MP4/QuickTime and other media containers fall back to AVAssetReader and contribute only their audio track.
- `WhisperService` — WhisperKit wrapper (load/transcribe). Despite the filename, this is WhisperKit, not whisper.cpp and not Apple Speech.
- `TinyASRService`: runs the shared engine in `tinyasr/kalam` on its own serial queue. Loads the pack ahead of the first dictation, and gives the memory back when another engine is chosen.
- `TinyASRPackManager`: downloads language packs (into `~/Library/Application Support/Kalam/models/tinyasr/`), checks their SHA-256, and unpacks them.
- `SarvamService` — Sarvam AI REST client (`POST /speech-to-text`, multipart, `api-subscription-key` header) + `TranscriptionEngine`/`SarvamMode` enums.
- `GlobalHotkeyManager` — Cmd+Shift+Space via Carbon RegisterEventHotKey (no Accessibility needed for the hotkey itself). Delivers both press and release; AppState turns them into tap-to-toggle vs hold-to-talk (release after ≥0.6 s stops and transcribes). Registration failure notifies the user. Disabled in App Store build.
- `KeychainHelper` — the Sarvam API key lives in the login keychain (never UserDefaults; a legacy plaintext value is auto-migrated on launch).
- `TextInsertionService` — clipboard + simulated Cmd+V. Checks `AXIsProcessTrusted()` first; if untrusted it notifies the user and leaves the text on the clipboard instead of failing silently. Clipboard-only in App Store build.
- `ModelManager` — downloads/locates WhisperKit CoreML models (HuggingFace cache layout under `~/Library/Application Support/Kalam/models/`).
- `HistoryManager` — persists transcription history.
- `NotificationService` — sounds + UNUserNotification feedback. Every failure path must surface here — no silent failures.

### Views (Sources/Kalam/Views/)
- `MainView` (popover, file picker, and popover drop target), `MainWindowView` (standalone file-transcription window), `SettingsView` (engine/model/language/hotkey), `WaveformView`, `HistoryView`, `RecordingIndicatorWindow` (floating overlay while recording).

### Key Flows
1. **Hotkey**: Cmd+Shift+Space (tap-toggle or hold-to-talk) → `AppState.handleHotkeyDown/Up` → record → stop → `performTranscription` (Sarvam, TinyASR, or WhisperKit) → personal-dictionary corrections (`applyDictionary`) → paste at cursor + clipboard + history.
2. **UI recording**: MainView button → same flow without paste.
3. **File transcription**: drop an audio file onto the status icon or popover, or choose it with the file picker → `AppState.transcribeFile` → the selected engine → personal-dictionary corrections → clipboard + history.

## Dual Build System
- **Direct distribution** (`./build-app.sh`): full features (hotkey, paste-at-cursor).
- **App Store** (`./build-appstore.sh`): `-DAPP_STORE_BUILD`, no hotkey/CGEvent paste.

## Required Permissions (direct build)
- **Microphone** — recording.
- **Accessibility** — paste-at-cursor only. If the app is re-signed/rebuilt with a *different* identity, the System Settings checkbox stays on but the grant is dead: remove the entry and re-add the app.
- Notifications — feedback banners.

## Reliability invariants (learned the hard way — keep them)
- Never assume the input sample rate; always read it from the tap format.
- Never append audio samples via `Task { @MainActor }` from the tap.
- Tell a hotkey tap from a hold by when the key moved (`CGEventSource.secondsSinceLastEventType`), never by when the app got to it, and not by the event's own time, which is its delivery. Starting a microphone can block the main thread for a second (Bluetooth), and a tap then looks like a hold and ends the recording at once.
- Every error path must produce a user-visible notification.
- Settings must persist (UserDefaults) — no in-memory-only defaults.
- Sarvam failures must fall back to an offline engine: TinyASR when an installed pack covers the language, otherwise local Whisper when a model is installed. TinyASR without its pack falls back to Whisper too, and says so.
- Recordings must be bounded: auto-stop on sustained silence (2 min) and a hard cap (10 min), constants in AudioCaptureService. Auto-ended recordings go to clipboard + history, never paste-at-cursor.
- The menu bar icon mirrors state (red = recording, ink = transcribing); don't add separate flash/animation mechanisms that fight it.
- `install.sh` is also the updater: validate the downloaded app and its signature before touching the installed bundle, preserve the prior bundle recoverably, restore it after any failed or interrupted update, and never modify Application Support or preferences during an update.

## TinyASR (`tinyasr/`)

Telegram's speech recognition library, and the engine code around it that both apps share. `tinyasr/README.md` has the reasons and the measurements.

- `upstream/` is Telegram's code, unmodified. Never edit it; `update.py` replaces it.
- `kalam/` is ours, in C: the pack catalogue, language choice, and `listen.c`, which gets every word out of a recording. Fix recognition problems here, once, not in the apps.
- The Mac app links `macos/CTinyASR.xcframework`, which is committed so that building it takes no Rust. After any change to `upstream/`, rebuild it with `build-macos.sh`; CI fails if it doesn't match.
- Test with `tinyasr/test.sh`. Measure any change to `listen.c` on real recordings: quiet, cut-off, and long ones are where the library drops speech without an error.
- Nothing in `kalam/` may follow the system's locale (`strtod`, `ctype.h`). The Linux app runs in the user's, and many write decimals with a comma.
- Everything must stay Apache 2.0 or MIT. TinyASR was GPL before 29 December 2026, and the `tinyasr` crate on crates.io still is.

## Linux port (`linux/`)

A separate Qt Quick/C++ app for Omarchy and Hyprland; apart from the TinyASR engine it shares no code with the Swift app, but it keeps its behaviour and the reliability invariants above. See `linux/README.md`.

- Build `linux/bin/build`, test `linux/bin/test`, install `linux/bin/install` (Arch package). The build compiles TinyASR first, so it needs Rust.
- **Sarvam is the default engine.** TinyASR and Local Whisper are opt-in: `whisper-cpp` is an optional dependency, and no pack or model is ever downloaded automatically.
- `backend.{h,cpp}` is the counterpart of `AppState`; one process per session, reached by the CLI over a socket (`ipc.*`).
- Global keys are Omarchy's: `omarchy-dictation-kalam` adapts `omarchy dictation start|stop|toggle` to the `kalam` CLI. There is no in-app hotkey code.
- Local Whisper = a `whisper-server` child process kept warm (`whisper.*`), not a linked library.
- TinyASR = the linked engine on a worker thread (`tinyasrengine.*`), with `packs.*` downloading into `~/.local/share/kalam/models/tinyasr/`.
- Paste = `wl-copy` + `wtype` (`inserter.*`); the key lives in the keyring via `secret-tool` (`secretstore.*`).
- Every visible string goes through `qsTr`/`tr`; add its Hindi to `linux/src/i18n/hi.json` (a test fails on stale keys).
