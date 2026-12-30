import AppKit
import XCTest
@testable import Kalam

/// The engine itself is tested in tinyasr/tests. These cover the Mac app
/// around it.
@MainActor
final class TinyASRTests: XCTestCase {
    private static let clips = URL(fileURLWithPath: #filePath)
        .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        .appendingPathComponent("tinyasr/tests")

    private var directory: URL!

    override func setUp() async throws {
        directory = FileManager.default.temporaryDirectory.appendingPathComponent("kalam-\(UUID().uuidString)")
    }

    override func tearDown() async throws {
        try? FileManager.default.removeItem(at: directory)
    }

    /// Tests that download packs or drive the whole app run when asked to:
    /// KALAM_FULL_TESTS=1 swift test
    private func requireFullTests() throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["KALAM_FULL_TESTS"] == "1", "Set KALAM_FULL_TESTS=1")
    }

    func testTheCatalogueIsReadable() {
        XCTAssertGreaterThan(TinyASRPack.all.count, 30)
        XCTAssertEqual(Set(TinyASRPack.all.map(\.id)).count, TinyASRPack.all.count)
        XCTAssertEqual(TinyASRPack.suggested.map(\.id), ["hi-mr-ur", "en-ru-uk"])
        XCTAssertEqual(TinyASRPack.suggested.map(\.fileSize), ["32 MB", "33 MB"])
        XCTAssertEqual(TinyASRPack.suggested.first?.name, "Hindi + Hinglish")
    }

    func testNothingIsInstalledAtFirst() {
        let manager = TinyASRPackManager(directory: directory)
        XCTAssertTrue(manager.installedPacks.isEmpty)
        XCTAssertFalse(manager.covers("auto"))
        XCTAssertEqual(manager.pack(for: "auto")?.id, "hi-mr-ur")
        XCTAssertEqual(manager.pack(for: "ur")?.id, "hi-mr-ur")
        XCTAssertEqual(manager.pack(for: "fr")?.id, "fr-de")
        XCTAssertNil(manager.pack(for: "ca"))
    }

    func testAMissingPackIsAnError() async {
        let service = TinyASRService(directory: directory)
        do {
            let text = try await service.transcribe(
                audioSamples: [Float](repeating: 0, count: 16_000), language: "hi", mode: .codemix)
            XCTFail("Transcribed without a pack: \(text)")
        } catch {
            XCTAssertTrue(error is TinyASRError, "\(error)")
        }
    }

    func testDownloadsPacksAndTranscribes() async throws {
        try requireFullTests()
        let manager = TinyASRPackManager(directory: directory)
        var reported = Set<Int>()
        let watching = manager.$downloadProgress.sink { progress in
            if let value = progress["hi-mr-ur"] { reported.insert(Int(value * 100)) }
        }
        try await manager.download(TinyASRPack.suggested[0])
        watching.cancel()
        XCTAssertGreaterThan(reported.count, 5, "The progress bar should move: \(reported.sorted())")
        XCTAssertEqual(manager.installedPacks, ["hi-mr-ur"])
        XCTAssertFalse(manager.isDownloading)
        XCTAssertTrue(manager.covers("auto"))
        XCTAssertFalse(manager.covers("en"))
        XCTAssertFalse(try FileManager.default.contentsOfDirectory(atPath: directory.path)
            .contains { $0.hasSuffix(".gz") || $0.hasSuffix(".part") })

        try await manager.download(TinyASRPack.suggested[1])
        XCTAssertEqual(manager.installedPacks, ["hi-mr-ur", "en-ru-uk"])

        let service = TinyASRService(directory: directory)
        let hinglish = try await AudioFileLoader.load(url: Self.clips.appendingPathComponent("hinglish.wav")).samples
        let english = try await AudioFileLoader.load(url: Self.clips.appendingPathComponent("english.wav")).samples

        let started = Date()
        let mixed = try await service.transcribe(audioSamples: hinglish, language: "auto", mode: .codemix)
        print("MEASURED first dictation, with loading: \(Date().timeIntervalSince(started)) s for \(hinglish.count / 16_000) s of audio")
        XCTAssertTrue(mixed.contains("movement control"), mixed)
        let again = Date()
        let native = try await service.transcribe(audioSamples: hinglish, language: "hi", mode: .transcribe)
        print("MEASURED next dictation: \(Date().timeIntervalSince(again)) s")
        XCTAssertTrue(native.contains("डिवाइस") && !native.contains("device"), native)
        let plain = try await service.transcribe(audioSamples: english, language: "auto", mode: .codemix)
        XCTAssertTrue(plain.contains("police officers"), plain)

        // Silence is "no speech", never words.
        do {
            let text = try await service.transcribe(
                audioSamples: [Float](repeating: 0, count: 80_000), language: "auto", mode: .codemix)
            XCTFail("Heard \"\(text)\" in silence")
        } catch {
            guard case TranscriptionError.processingFailed = error else { return XCTFail("\(error)") }
        }

        try manager.delete(TinyASRPack.suggested[0])
        XCTAssertEqual(manager.installedPacks, ["en-ru-uk"])
    }

    /// The whole path a dropped file takes, with the real app state: decode,
    /// engine, dictionary, history, clipboard. It writes the settings,
    /// keychain, and clipboard of whoever runs it, so it is for CI.
    func testTheAppTranscribesAFileWithTinyASR() async throws {
        try requireFullTests()
        let app = AppState.shared
        app.transcriptionEngine = .tinyASR
        app.selectedLanguage = "auto"
        app.sarvamMode = .codemix
        XCTAssertFalse(app.canTranscribe)

        await app.downloadPack(TinyASRPack.suggested[0])
        XCTAssertTrue(app.canTranscribe)
        app.dictionaryRules = [DictionaryRule(from: "device", to: "DEVICE")]

        let clip = Self.clips.appendingPathComponent("hinglish.wav")
        await app.transcribeFile(url: clip)
        XCTAssertTrue(app.currentTranscription.contains("यह DEVICE को"), app.currentTranscription)
        XCTAssertEqual(NSPasteboard.general.string(forType: .string), app.currentTranscription)
        XCTAssertEqual(app.transcriptionHistory.first?.sourceFile, "hinglish.wav")
        XCTAssertFalse(app.isProcessing)

        app.sarvamMode = .transcribe
        await app.transcribeFile(url: clip)
        XCTAssertTrue(app.currentTranscription.contains("डिवाइस"), app.currentTranscription)

        // Sarvam refuses a wrong key; the recording must survive that.
        app.transcriptionEngine = .sarvam
        app.sarvamAPIKey = "not-a-key"
        app.sarvamMode = .codemix
        await app.transcribeFile(url: clip)
        XCTAssertTrue(app.currentTranscription.contains("DEVICE"), app.currentTranscription)
        app.sarvamAPIKey = ""

        // A language whose pack is missing says which one to download.
        app.transcriptionEngine = .tinyASR
        app.selectedLanguage = "fr"
        XCTAssertFalse(app.canTranscribe)
        app.selectedLanguage = "auto"
        app.dictionaryRules = []
    }
}
