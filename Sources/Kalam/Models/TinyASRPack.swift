import Foundation
import KalamTinyASR

/// A TinyASR language pack. The catalogue is tinyasr/kalam/catalogue.c, which
/// the Linux app uses too.
struct TinyASRPack: Identifiable {
    /// The catalogue's own entry; it lives as long as the app.
    let entry: UnsafePointer<kalam_tinyasr_pack>

    var id: String { String(cString: entry.pointee.id) }
    var name: String { String(cString: entry.pointee.name) }
    /// What else to know about it, or an empty string.
    var note: String { String(cString: entry.pointee.note) }
    var fileSize: String { "\(Int((Double(entry.pointee.file.download_size) / 1_000_000).rounded())) MB" }

    /// Every pack, the most useful to Kalam's users first.
    static let all: [TinyASRPack] = {
        var count = 0
        guard let first = kalam_tinyasr_packs(&count) else { return [] }
        return (0..<count).map { TinyASRPack(entry: first + $0) }
    }()

    /// The packs Kalam recommends: Hindi with Hinglish, and English.
    static let suggested = Array(all.prefix(2))
}
