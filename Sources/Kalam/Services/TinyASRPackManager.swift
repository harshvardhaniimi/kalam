import CryptoKit
import Foundation
import KalamTinyASR

/// Downloads TinyASR's language packs from Telegram's page on Hugging Face,
/// and knows which ones are installed. Each file is checked against the
/// catalogue's checksum before it is unpacked.
@MainActor
class TinyASRPackManager: ObservableObject {
    @Published private(set) var installedPacks: Set<String> = []
    /// The pack being downloaded, by id. One at a time.
    @Published private(set) var downloadProgress: [String: Double] = [:]

    let directory: URL

    var isDownloading: Bool { !downloadProgress.isEmpty }

    /// Tests pass a directory of their own.
    init(directory: URL? = nil) {
        self.directory = directory ?? FileManager.default
            .urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent(AppBrand.appSupportDirectoryName, isDirectory: true)
            .appendingPathComponent("models", isDirectory: true)
            .appendingPathComponent("tinyasr", isDirectory: true)
        try? FileManager.default.createDirectory(at: self.directory, withIntermediateDirectories: true)
        checkInstalledPacks()
    }

    func checkInstalledPacks() {
        installedPacks = Set(TinyASRPack.all.filter {
            kalam_tinyasr_installed(directory.path, $0.entry)
        }.map(\.id))
    }

    func isInstalled(_ pack: TinyASRPack) -> Bool {
        installedPacks.contains(pack.id)
    }

    /// The pack that does or would do a language ("auto", "hi"), an installed
    /// one when there is one. Nil when TinyASR doesn't have the language.
    func pack(for language: String) -> TinyASRPack? {
        guard let entry = kalam_tinyasr_pack_for(directory.path, language) else { return nil }
        return TinyASRPack(entry: entry)
    }

    /// Whether a language can be transcribed right now.
    func covers(_ language: String) -> Bool {
        guard let pack = pack(for: language) else { return false }
        return isInstalled(pack)
    }

    /// Download a pack. The first one also brings the voice detector and the
    /// language detector, about 6 MB that every pack shares.
    func download(_ pack: TinyASRPack) async throws {
        guard !isDownloading else {
            throw ModelError.downloadInProgress
        }
        downloadProgress[pack.id] = 0
        defer {
            downloadProgress.removeAll()
            checkInstalledPacks()
        }

        var sharedCount = 0
        let shared = UnsafeBufferPointer(start: kalam_tinyasr_shared_files(&sharedCount), count: sharedCount)
        let files = shared.filter { !isWhole($0) } + [pack.entry.pointee.file]
        let total = files.reduce(0.0) { $0 + Double($1.download_size) }
        var finished = 0.0

        for file in files {
            let address = String(cString: kalam_tinyasr_source) + String(cString: file.name) + ".gz"
            guard let url = URL(string: address) else { throw ModelError.downloadFailed }
            let before = finished, size = Double(file.download_size)
            let progress = DownloadProgress { [weak self] fraction in
                Task { @MainActor [weak self] in
                    // A report can arrive after the download has ended.
                    guard let self, self.downloadProgress[pack.id] != nil else { return }
                    self.downloadProgress[pack.id] = (before + size * fraction) / total
                }
            }

            let (download, response) = try await URLSession.shared.download(from: url, delegate: progress)
            defer { try? FileManager.default.removeItem(at: download) }
            guard (response as? HTTPURLResponse)?.statusCode == 200 else {
                throw ModelError.downloadFailed
            }
            let directory = self.directory
            try await Task.detached(priority: .userInitiated) {
                try Self.install(download, as: file, in: directory)
            }.value
            finished += size
        }
    }

    /// Delete a pack's file from disk. The shared detectors stay.
    func delete(_ pack: TinyASRPack) throws {
        defer { checkInstalledPacks() }
        try FileManager.default.removeItem(at: location(of: pack.entry.pointee.file))
    }

    private func location(of file: kalam_tinyasr_file) -> URL {
        directory.appendingPathComponent(String(cString: file.name))
    }

    private func isWhole(_ file: kalam_tinyasr_file) -> Bool {
        let attributes = try? FileManager.default.attributesOfItem(atPath: location(of: file).path)
        return (attributes?[.size] as? UInt64) == file.size
    }

    nonisolated private static func install(_ download: URL, as file: kalam_tinyasr_file, in directory: URL) throws {
        let handle = try FileHandle(forReadingFrom: download)
        defer { try? handle.close() }
        var checksum = SHA256()
        while let part = try handle.read(upToCount: 1 << 20), !part.isEmpty {
            checksum.update(data: part)
        }
        let digest = checksum.finalize().map { String(format: "%02x", $0) }.joined()
        guard digest == String(cString: file.sha256) else {
            throw TinyASRError.damagedDownload
        }
        var file = file
        guard kalam_tinyasr_unpack(download.path, directory.path, &file, nil, 0) else {
            throw TinyASRError.couldNotInstall
        }
    }
}

/// Reports how much of a download has arrived. URLSession's async calls don't
/// send byte counts to a delegate, but they do hand it the task.
private final class DownloadProgress: NSObject, URLSessionTaskDelegate, @unchecked Sendable {
    private let report: @Sendable (Double) -> Void
    private var observation: NSKeyValueObservation?

    init(report: @escaping @Sendable (Double) -> Void) {
        self.report = report
    }

    func urlSession(_ session: URLSession, didCreateTask task: URLSessionTask) {
        observation = task.progress.observe(\.fractionCompleted) { [report] progress, _ in
            report(progress.fractionCompleted)
        }
    }
}
