import Foundation
import KalamTinyASR

/// Telegram's TinyASR, running inside Kalam. What to do with the audio is in
/// tinyasr/kalam, shared with the Linux app; this keeps it on a queue of its
/// own, with the language pack loaded between dictations.
final class TinyASRService: @unchecked Sendable {
    private let engine: OpaquePointer
    // The engine is used from this queue only. It passes the high priority on
    // to its own threads, which keeps them on the performance cores.
    private let queue = DispatchQueue(label: "io.kalam.tinyasr", qos: .userInitiated)

    /// `directory` is where TinyASRPackManager puts the language packs.
    init(directory: URL) {
        engine = kalam_tinyasr_new(directory.path)
    }

    deinit {
        kalam_tinyasr_free(engine)
    }

    /// Load the pack for a language ("auto", "hi") ahead of the first
    /// dictation. A pack that can't be loaded is reported when there is audio
    /// for it.
    func warm(language: String) {
        queue.async { [self] in
            _ = kalam_tinyasr_warm(engine, language, nil, 0)
        }
    }

    /// Give back the pack's memory, about 100 MB.
    func unload() {
        queue.async { [self] in
            kalam_tinyasr_unload(engine)
        }
    }

    /// Transcribe 16 kHz mono float samples. `language` is a code, or "auto"
    /// to detect it among the installed packs.
    func transcribe(audioSamples: [Float], language: String, mode: SarvamMode) async throws -> String {
        try await withCheckedThrowingContinuation { continuation in
            queue.async { [self] in
                var problem = [CChar](repeating: 0, count: 256)
                let heard = audioSamples.withUnsafeBufferPointer { samples in
                    kalam_tinyasr_transcribe(
                        engine, language, mode == .transcribe,
                        samples.baseAddress, samples.count, &problem, problem.count
                    )
                }
                guard let heard else {
                    continuation.resume(throwing: TinyASRError.failed(String(cString: problem)))
                    return
                }
                let text = String(cString: heard)
                kalam_tinyasr_free_text(heard)
                if text.isEmpty {
                    continuation.resume(throwing: TranscriptionError.processingFailed)
                } else {
                    continuation.resume(returning: text)
                }
            }
        }
    }
}

enum TinyASRError: LocalizedError {
    case failed(String)
    case packNeeded(String)
    case languageNotAvailable
    case damagedDownload
    case couldNotInstall

    var errorDescription: String? {
        switch self {
        case .failed(let detail):
            return "TinyASR could not transcribe that: \(detail)."
        case .packNeeded(let name):
            return "The \(name) language pack for TinyASR is not installed. Download it in Settings."
        case .languageNotAvailable:
            return "TinyASR has no pack for this language. Choose another language or engine in Settings."
        case .damagedDownload:
            return "The download was damaged. Try again."
        case .couldNotInstall:
            return "The language pack could not be saved. Check that there is free disk space."
        }
    }
}
