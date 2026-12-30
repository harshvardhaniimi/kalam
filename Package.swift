// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "Kalam",
    platforms: [
        .macOS(.v14)
    ],
    products: [
        .executable(
            name: "Kalam",
            targets: ["Kalam"]
        )
    ],
    dependencies: [
        .package(url: "https://github.com/argmaxinc/WhisperKit.git", from: "0.9.0"),
    ],
    targets: [
        .executableTarget(
            name: "Kalam",
            dependencies: [
                .product(name: "WhisperKit", package: "WhisperKit"),
                "KalamTinyASR",
            ],
            path: "Sources/Kalam",
            linkerSettings: [
                .linkedFramework("AVFoundation"),
                .linkedFramework("AppKit"),
                .linkedFramework("Carbon")
            ]
        ),
        // Telegram's TinyASR (tinyasr/README.md). The engine code is shared
        // with the Linux app; the library under it is prebuilt from the
        // source in tinyasr/upstream, so building Kalam takes no Rust.
        .target(
            name: "KalamTinyASR",
            dependencies: ["CTinyASR"],
            path: "tinyasr/kalam",
            linkerSettings: [.linkedLibrary("z")]
        ),
        .binaryTarget(
            name: "CTinyASR",
            path: "tinyasr/macos/CTinyASR.xcframework"
        ),
        .testTarget(
            name: "KalamTests",
            dependencies: ["Kalam"],
            path: "Tests/KalamTests"
        ),
    ]
)
