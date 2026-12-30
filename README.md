# Kalam 🖋️

Speech-to-text dictation built for Hindi + English (including code-mixed Hinglish), for macOS and Linux.
Press a key in any app, speak, and the text appears at your cursor.
Transcription runs on-device with Telegram's TinyASR or OpenAI Whisper, or through Sarvam AI's cloud engine for the best Hindi accuracy available.

> **New: Telegram's 33 MB speech model runs in Kalam.**
> [TinyASR](https://huggingface.co/TelegramMessenger/TinyASR) understands Hindi, English, and Hinglish offline from one 32 MB download.
> The Whisper model that Kalam recommends for Hindi is 1.6 GB.
> See [how it compares](tinyasr/README.md#how-accurate-it-is), or [what to pick](#engine--model-selection-guide).

| Platform | App | Start here |
| --- | --- | --- |
| **macOS** 14+ (Apple Silicon) | Native Swift menu bar app, in the repository root | This README |
| **Linux** ([Omarchy](https://omarchy.org): Arch + Hyprland) | Qt Quick app with an Omarchy bar widget, in [`linux/`](linux/) | [`linux/README.md`](linux/README.md) |

Both apps share the same behaviour (engines, personal dictionary, history, export formats).
They also share the TinyASR engine, in [`tinyasr/`](tinyasr/); the rest of their code is separate.
The site at [harshvardhaniimi.github.io/kalam](https://harshvardhaniimi.github.io/kalam/) covers both.

### Linux at a glance

> **The Linux version has only been tested on Omarchy.**
> Its dictation keys and bar widget are built on Omarchy's own tooling, so other distributions and desktops are untried.

<p align="center">
  <img src="docs/assets/screenshots/linux/transcript.png" alt="Kalam on Omarchy showing a finished Hindi + English transcript" width="520">
</p>

```bash
git clone https://github.com/harshvardhaniimi/kalam.git && cd kalam && linux/bin/install
omarchy-install-dictation-kalam
```

Then press `Alt + Space` to start and stop dictating, or hold `Alt + Right Alt` to talk.
Sarvam AI is the default engine on Linux; TinyASR and Local Whisper are optional and download only when you ask.
Everything else about the Linux app is in [`linux/README.md`](linux/README.md).

The rest of this README describes the macOS app.

![macOS](https://img.shields.io/badge/macOS-14.0+-blue)
![Linux](https://img.shields.io/badge/Linux-Omarchy-green)
![Swift](https://img.shields.io/badge/Swift-5.9+-orange)
![License](https://img.shields.io/badge/license-MIT-green)

## Features

🔒 **Private by Default** - The TinyASR and local Whisper engines keep everything on your Mac: no cloud, no telemetry, no subscriptions.

🪶 **Offline Hinglish in 32 MB** - TinyASR, made by Telegram, runs entirely on your Mac and writes Hinglish the way people type it, with English words in English letters.
Language packs for 74 languages are 30 to 40 MB each.

🇮🇳 **Hindi + English, Properly** - Choose the Sarvam AI engine (Saaras v3) for the best Hindi/Hinglish accuracy — roughly half the word-error rate of Whisper large-v3 on spontaneous Hindi — with a code-mix mode that keeps Hinglish natural.
Saaras v3 supports 22 Indian languages (Hindi, Tamil, Telugu, Bengali, Marathi, Gujarati, Kannada, Malayalam, Punjabi, Odia, and more) plus Indian English, with automatic language detection.
Needs a free API key from [dashboard.sarvam.ai](https://dashboard.sarvam.ai); falls back to TinyASR or local Whisper automatically if the network fails.

📖 **Personal Dictionary** - Teach it the words engines keep getting wrong (names, acronyms, course codes).
Corrections are whole-word, case-insensitive, and apply to every transcript.

🎨 **Beautiful Native UI** - Retro-inspired design with modern refinement, featuring a menu bar app and full window interface.

🎙️ **Real-time Recording** - Record directly from your microphone with live audio level visualization.

📁 **File Transcription** - Drag & drop audio files (MP3, WAV, M4A, etc.) for batch transcription.

🌍 **Multi-language Support** - Transcribe in 70+ languages including English, Spanish, French, German, Chinese, Japanese, and more.

📊 **Multiple Model Sizes** - Choose from 5 model sizes (tiny to large) based on your needs and hardware capabilities.

💾 **History & Search** - Automatic history saving with full-text search across all transcriptions.

📤 **Export Options** - Export as Text, Markdown, JSON, or SRT subtitle format.

⚡ **Apple Silicon Optimized** - Leverages Metal and Accelerate frameworks for blazing-fast performance on M1/M2/M3 Macs.

⌨️ **Global Hotkey, Two Ways** - Tap Cmd+Shift+Space to start/stop, or hold it down and release — walkie-talkie style.
Text is automatically inserted at your cursor and copied to clipboard.

⏱️ **Live Recording Indicator** - A floating pill follows your cursor showing elapsed time and your real voice level; the menu bar icon turns red while recording and purple while transcribing.

🛑 **Forgiving by Design** - Recordings auto-stop after 2 minutes of silence or 10 minutes total, so a forgotten hotkey never becomes an hour-long recording.

🚀 **Auto-Setup** - First launch automatically downloads the base model, and Kalam can start itself at login (Settings → General).

🔔 **Smart Notifications** - Audio/visual feedback when recording starts, stops, transcription completes — and clear, actionable messages when something goes wrong.

## Kalam in Action

Kalam stays in your menu bar until you need it.
Tap or hold `Cmd+Shift+Space` from any app, speak, and let the transcript appear at your cursor.

<p align="center">
  <img src="docs/assets/screenshots/macos/kalam-ready-file-drop.png" alt="Kalam menu-bar popover ready to transcribe with an audio-file button and drag-to-transcribe instruction" width="520">
</p>

<table>
  <tr>
    <td width="50%" align="center"><strong>Speak and review</strong></td>
    <td width="50%" align="center"><strong>Find it later</strong></td>
  </tr>
  <tr>
    <td><img src="docs/assets/screenshots/macos/kalam-transcript-blurred.png" alt="Kalam showing a completed transcript with private text blurred" width="100%"></td>
    <td><img src="docs/assets/screenshots/macos/kalam-history-blurred.png" alt="Kalam transcription history with private text blurred" width="100%"></td>
  </tr>
  <tr>
    <td valign="top">Review the result, copy it, or start another recording.</td>
    <td valign="top">Search local history by phrase and see each recording's duration.</td>
  </tr>
</table>

<sub>Transcript content is intentionally blurred in these public screenshots.</sub>

## Installation

### Option 1: Quick Install (Recommended)

Run this in Terminal:
```bash
curl -sL https://raw.githubusercontent.com/harshvardhaniimi/kalam/main/install.sh | bash
```

Then right-click the app in Applications and select "Open" (first time only).
Run the same command again whenever you want to update Kalam to the latest GitHub release.
Updates preserve your settings, downloaded models, and transcription History, and keep the prior app bundle as a recoverable backup.

### Option 2: Build from Source

1. **Clone the repository:**
   ```bash
   git clone https://github.com/harshvardhaniimi/kalam.git
   cd kalam
   ```

2. **Build the app:**
   ```bash
   ./build-app.sh
   ```

3. **Run:**
   ```bash
   open Kalam.app
   ```

Or open `Package.swift` in Xcode and press ⌘+R.

### Option 3: Manual Download

1. **Download** the latest `Kalam.zip` from [Releases](https://github.com/harshvardhaniimi/kalam/releases)
2. **Unzip** and move `Kalam.app` to your Applications folder
3. **Remove quarantine** (required for apps not notarized with Apple):
   ```bash
   xattr -cr /Applications/Kalam.app
   ```
4. **Open the app** - Right-click → Open (first time only)

## Quick Start

### First Launch

1. **Launch Kalam** — Look for the waveform icon in the menu bar.
2. **Allow Microphone access** — macOS asks the first time you record.
3. **Allow Accessibility access if you want auto-insert** — The hotkey and clipboard still work without it.
4. **Choose an engine** — Use TinyASR for private, offline dictation in Hindi, English, or Hinglish, or add a Sarvam API key for the cloud engine.
   Local Whisper is the default until you change it.
5. **Download a language pack** — In Settings, download "Hindi + Hinglish" (32 MB) under TinyASR Language Packs.
   It also takes over if Sarvam can't be reached.
6. **Press `Cmd+Shift+Space` anywhere** — Tap to toggle or hold to talk.

<table>
  <tr>
    <td width="50%" align="center"><strong>1. Choose your engine</strong></td>
    <td width="50%" align="center"><strong>2. Download a language pack</strong></td>
  </tr>
  <tr>
    <td><img src="docs/assets/screenshots/macos/kalam-transcription-engine.png" alt="Kalam settings with TinyASR by Telegram selected as the transcription engine" width="100%"></td>
    <td><img src="docs/assets/screenshots/macos/kalam-language-packs.png" alt="Kalam settings showing the Hindi + Hinglish language pack installed and the English pack ready to download" width="100%"></td>
  </tr>
  <tr>
    <td valign="top">TinyASR and Whisper run on your Mac. Sarvam is optional and sends recorded audio to its cloud service.</td>
    <td valign="top">A downloaded pack also takes over automatically if Sarvam is unavailable.</td>
  </tr>
</table>

<table>
  <tr>
    <td width="50%" align="center"><strong>3. Make Kalam easy to reach</strong></td>
    <td width="50%" align="center"><strong>4. Teach it your vocabulary</strong></td>
  </tr>
  <tr>
    <td><img src="docs/assets/screenshots/macos/kalam-settings-general.png" alt="Kalam general settings for launch at login and the global hotkey" width="100%"></td>
    <td><img src="docs/assets/screenshots/macos/kalam-personal-dictionary.png" alt="Kalam personal dictionary settings and app information" width="100%"></td>
  </tr>
  <tr>
    <td valign="top">Start at login and keep the global hotkey enabled for dictation from any app.</td>
    <td valign="top">Add names, acronyms, and specialist terms once so future transcripts use the right spelling.</td>
  </tr>
</table>

### Using the Global Hotkey (Recommended)

The fastest way to transcribe — two styles, same key:

- **Tap to toggle**: press Cmd+Shift+Space, speak, press it again to stop and transcribe.
- **Hold to talk**: hold Cmd+Shift+Space down, speak, release — great for quick one-liners.

Either way, the text appears at your cursor and is copied to the clipboard.
A floating indicator near your cursor shows the elapsed time and your live voice level while recording.

**Example:** Writing an email? Click in the email body, press Cmd+Shift+Space, speak your message, press Cmd+Shift+Space again. The transcribed text appears in your email!

### Using the Menu Bar App

1. **Click the menu bar icon**
2. **Click "Record"** and speak
3. **Click "Stop Recording"** when done
4. **Copy to clipboard** to use the text elsewhere

### Transcribing Files

1. **Drag and drop** a WAV, MP3, M4A, or FLAC file onto the Kalam menu bar icon or the open popover.
2. **Wait** while Kalam transcribes it with your selected engine and model.
3. **Paste immediately** because the completed transcript is copied to your clipboard automatically and saved in searchable History.

Prefer the keyboard?
Open Kalam and choose the waveform-plus button to select an audio file with the standard macOS file picker.

**Supported audio formats:** WAV/WAVE/W64, MP3/MP2/MP1, M4A/M4B/M4R, AAC/ADTS, AIFF/AIF/AIFC, CAF, FLAC, OGG/OGA/Opus, AU/SND, AC-3/E-AC-3, AMR/AWB, and 3GP/3G2.
Kalam also accepts MP4/M4V and QuickTime MOV/QT/QTA files and extracts only their audio track.
Additional formats can work whenever macOS AVFoundation can decode their audio codec.

## Engine & Model Selection Guide

**Three engines** (Settings → Transcription Engine):

| Engine | Where it runs | Best for | Needs |
|--------|---------------|----------|-------|
| TinyASR (Telegram) | On your Mac | Private, offline Hindi, English, and Hinglish | A 32 MB language pack |
| Local Whisper | On your Mac | Offline English at the highest accuracy, with a larger model | A model of 75 MB to 3.1 GB |
| Sarvam AI (Saaras v3) | Cloud API | Hindi, Hinglish, code-mixed speech | Free API key from [dashboard.sarvam.ai](https://dashboard.sarvam.ai) |

**TinyASR language packs** (Settings → TinyASR Language Packs):

| Pack | Size | Best for |
|------|------|----------|
| Hindi + Hinglish | 32 MB | Hindi, Hinglish, and plain English. **Start here.** |
| English | 33 MB | Dictating mostly in English; it is more accurate there than the Hindi pack |
| 35 more | 30-40 MB | Other languages, from Arabic to Vietnamese |

The first pack brings 6 MB of shared files with it.
With Auto Detect, Kalam works out which of your packs a recording needs.
Under Output style you choose how English words in Hindi are written: "मेरा laptop hang हो गया" or "मेरा लैपटॉप हैंग हो गया".

**Local Whisper models** (Settings → Speech Models):

| Model       | Size   | Speed  | Best For                                        |
|-------------|--------|--------|--------------------------------------------------|
| Tiny        | 75 MB  | ⚡⚡⚡⚡  | Quick English notes                              |
| Base        | 142 MB | ⚡⚡⚡   | General English use                              |
| Small       | 466 MB | ⚡⚡    | Better English accuracy                          |
| Medium      | 1.5 GB | ⚡     | High accuracy                                    |
| Large Turbo | 1.6 GB | ⚡⚡    | Hindi + English, and the best Whisper model for Hindi |
| Large       | 3.1 GB | ⚡     | Maximum accuracy, slowest                        |

**Recommendation:** use Sarvam for Hindi/Hinglish dictation when you are online and don't mind the cloud, and TinyASR when you want to stay offline.
The tiny/base/small Whisper models are effectively English-only — their Hindi word-error rates are far too high for real use.

## System Requirements

- **macOS 14.0 (Sonoma) or later** (for Linux, see [`linux/README.md`](linux/README.md))
- **RAM:**
  - 8 GB minimum (for TinyASR and the tiny/base models)
  - 16 GB recommended (for small/medium models)
  - 32 GB for large model
- **Storage:** 30-40 MB per TinyASR language pack, 75 MB - 3.1 GB per Whisper model
- **Microphone** (for recording)

**Performance Notes:**
- Apple Silicon (M1/M2/M3) provides ~10x better performance than Intel
- Base model on M1: ~6 seconds to transcribe 1 minute of audio
- Real-time transcription possible on Apple Silicon with small models

## Privacy

🔒 **Private by default, honest about the exception:**

- ✅ With the **local Whisper engine** (default) or **TinyASR**, all processing happens on your Mac — audio never leaves your device, no internet needed after the download.
- ⚠️ With the optional **Sarvam AI engine**, recorded audio is sent to Sarvam's servers for transcription — that's the trade for the best Hindi accuracy. Switch engines any time in Settings.
- ✅ No data collection or telemetry in the app itself.
- ✅ Transcription history is stored locally only.
- ✅ Your Sarvam API key is stored in the macOS Keychain, never in plaintext.

Models are downloaded once from Hugging Face and stored locally:
```
~/Library/Application Support/Kalam/models/
```

## Technical Details

**Architecture:**
- **Language**: Swift 5.9+
- **UI Framework**: SwiftUI
- **Audio**: AVFoundation
- **ML Backends**: OpenAI Whisper via [WhisperKit](https://github.com/argmaxinc/WhisperKit) (CoreML), and [TinyASR](https://github.com/dkaraush/tinyasr) (Rust, on the CPU) through the engine in [`tinyasr/`](tinyasr/)
- **Acceleration**: Apple Neural Engine + CoreML on Apple Silicon for Whisper

**Design Philosophy:**
- Native macOS design patterns
- Retro-inspired but modern aesthetic
- Clean, minimal interface
- Keyboard-first workflow
- Subtle, purposeful animations

## Keyboard Shortcuts

- **Cmd+Shift+Space** (anywhere in macOS) - Tap to start/stop recording, or hold to talk; text auto-inserts at cursor
- `⌘+C` - Copy transcription

### Global Hotkey

The global hotkey (Cmd+Shift+Space) works out of the box - **no Accessibility permissions required** for the hotkey itself!

You can:
- Record from any application
- Have text automatically inserted at your cursor
- Text is also copied to clipboard as backup

**Note:** Text insertion at cursor still requires Accessibility permissions.

## Roadmap

- [x] Core transcription functionality
- [x] Menu bar app interface
- [x] Full window interface
- [x] Model management with auto-download
- [x] History with search
- [x] Export functionality
- [x] Global hotkey (Cmd+Shift+Space) for quick recording
- [x] Hold-to-talk (press and hold the hotkey, release to transcribe)
- [x] Text insertion at cursor position
- [x] Audio/visual feedback notifications
- [x] Sarvam AI engine for Hindi/Hinglish (with automatic local fallback)
- [x] Whisper large-v3-turbo model for local multilingual use
- [x] Personal dictionary (custom vocabulary corrections)
- [x] Auto-stop on silence / maximum duration
- [x] Launch at login
- [x] Live recording indicator with elapsed time
- [x] Linux version for Omarchy ([`linux/`](linux/); tested only on Omarchy)
- [x] TinyASR engine for offline Hindi/Hinglish in a 32 MB download
- [ ] Streaming transcription (real-time results via Sarvam WebSocket)
- [ ] Speaker diarization
- [ ] Timestamp display
- [ ] Configurable hotkey (currently Cmd+Shift+Space - no permissions required)
- [ ] App Store distribution

## Contributing

Contributions are welcome! Please feel free to submit pull requests or open issues.

## Troubleshooting

**App doesn't appear in menu bar:**
- Check that `LSUIElement` is set in Info.plist
- Restart the app

**Global hotkey (Cmd+Shift+Space) not working:**
- Make sure the hotkey is enabled in Settings
- Check if another app is using the same hotkey (e.g., Spotlight, another app)
- Restart the app

**Text not inserting at cursor:**
- Enable Accessibility permissions (see above)
- The text is always copied to clipboard as a backup - use Cmd+V to paste
- Make sure you're focused in a text input field

**Microphone not working (checkbox looks enabled but recording fails):**
- macOS ties permissions to the app's code signature; after updating Kalam the old grant can go stale even though the checkbox stays on.
- Fix: `tccutil reset Microphone io.kalam.app` in Terminal, relaunch Kalam, and allow when prompted.
- Same idea for paste-at-cursor: remove the Kalam entry in System Settings → Privacy & Security → Accessibility and re-add `/Applications/Kalam.app`.

**Sarvam engine errors:**
- Check the API key in Settings (get one at dashboard.sarvam.ai) and your internet connection.
- Kalam automatically falls back to an offline engine when Sarvam is unreachable, so download the Hindi + Hinglish language pack (or a Whisper model) as a safety net.

**Model didn't auto-download on first launch:**
- Check internet connection
- Go to Settings and manually download the base model
- Check ~/Library/Application Support/Kalam/models/

**Poor transcription quality:**
- For Hindi or Hinglish offline, switch to TinyASR; the small Whisper models are English-only in practice
- With Whisper, try a larger model (small or medium)
- Ensure good audio quality (clear voice, minimal background noise)
- Check microphone input levels
- Speak clearly and avoid background noise

**Slow performance:**
- Use a smaller model (tiny or base)
- Close resource-intensive apps
- Check Activity Monitor for CPU/RAM usage

**Model download fails:**
- Check internet connection
- Try again (downloads can be large)
- Manually download from Hugging Face if needed

## Uninstall

To completely remove Kalam and all its data:

```bash
curl -sL https://raw.githubusercontent.com/harshvardhaniimi/kalam/main/uninstall.sh | bash
```

Or manually:
1. Quit Kalam
2. Delete `/Applications/Kalam.app`
3. Delete `~/Library/Application Support/Kalam/` (contains models and history)

## Contributing & Feedback

**We welcome your feedback!** This project is actively maintained and we'd love to hear from you:

- 🐛 **Bug Reports**: [Open an issue](https://github.com/harshvardhaniimi/kalam/issues) with detailed steps to reproduce
- 💡 **Feature Requests**: Describe the feature and why it would be useful
- 🔧 **Pull Requests**: Contributions are welcome! Please open an issue first to discuss major changes
- 💬 **General Feedback**: Share your experience using Kalam

### A Note on Development

This application was **entirely vibe coded** using [Claude Code](https://claude.ai/code) - Anthropic's AI coding assistant. The entire codebase, from architecture to implementation, was developed through conversational AI pair programming. We believe this represents an exciting new paradigm in software development.

If you encounter any quirks or have suggestions for improvement, please don't hesitate to reach out!

## Credits

- **TinyASR** - Telegram's small on-device speech recognition models and library: https://huggingface.co/TelegramMessenger/TinyASR
- **OpenAI Whisper** - The incredible speech recognition model: https://github.com/openai/whisper
- **WhisperKit** - Swift-native Whisper on Apple platforms: https://github.com/argmaxinc/WhisperKit
- **Design inspiration** - Apple HIG, Claude.ai, classic Mac apps

## License

MIT License - see LICENSE file for details.

This project uses OpenAI's Whisper model, which is also licensed under MIT, and Telegram's TinyASR, which is licensed under [Apache 2.0](tinyasr/upstream/LICENSE).

## Support

- 🐛 Report issues on GitHub
- ⭐ Star the project if you find it useful!

## Author

Created with [Claude Code](https://claude.ai/code) by **Dr. Harshvardhan**

- 🌐 Website: [harsh17.in](https://harsh17.in)
- 💻 GitHub: [@harshvardhaniimi](https://github.com/harshvardhaniimi)
- 🔗 LinkedIn: [harshvardhaniimi](https://www.linkedin.com/in/harshvardhaniimi/)
- 🧵 Threads: [@harsh17.in](https://www.threads.net/@harsh17.in)
- 📧 Email: hello@harsh17.in

---

**Note**: This app is not affiliated with OpenAI, Telegram, or Anthropic. Whisper is an open-source model created by OpenAI, and TinyASR is one created by Telegram.
