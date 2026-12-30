import AppKit
let size = NSSize(width: 64, height: 64), image = NSImage(size: size)
image.lockFocus(); NSColor.white.setFill(); NSRect(origin: .zero, size: size).fill(); image.unlockFocus()
let url = URL(fileURLWithPath: "/tmp/white-\(ProcessInfo.processInfo.processIdentifier).png")
try NSBitmapImageRep(data: image.tiffRepresentation!)!.representation(using: .png, properties: [:])!.write(to: url)
for s in NSScreen.screens { try NSWorkspace.shared.setDesktopImageURL(url, for: s); print(s.localizedName, s.frame, s.backingScaleFactor) }
