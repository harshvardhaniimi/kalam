// ax <app> dump | press <label> | pick <popup label or value> <item> | wait <text> <seconds>
//          | scroll <0...1> | text | dictated <seconds> | windows
import AppKit
import ApplicationServices

let arguments = CommandLine.arguments
guard arguments.count > 2, let running = NSWorkspace.shared.runningApplications.first(where: { $0.localizedName == arguments[1] }) else {
    print("not running"); exit(3)
}
if !AXIsProcessTrusted() { print("no accessibility permission"); exit(4) }
let app = AXUIElementCreateApplication(running.processIdentifier)

func value(_ e: AXUIElement, _ name: String) -> CFTypeRef? {
    var out: CFTypeRef?
    return AXUIElementCopyAttributeValue(e, name as CFString, &out) == .success ? out : nil
}
func text(_ e: AXUIElement, _ name: String) -> String { (value(e, name) as? String) ?? (value(e, name) as? NSNumber)?.stringValue ?? "" }
func children(_ e: AXUIElement) -> [AXUIElement] { (value(e, kAXChildrenAttribute) as? [AXUIElement]) ?? [] }
func labels(_ e: AXUIElement) -> [String] {
    [kAXTitleAttribute, kAXDescriptionAttribute, kAXValueAttribute, kAXHelpAttribute].map { text(e, $0) }.filter { !$0.isEmpty }
}
func walk(_ e: AXUIElement, _ depth: Int = 0, _ visit: (AXUIElement, Int) -> Bool) -> Bool {
    if visit(e, depth) { return true }
    if depth > 40 { return false }
    for c in children(e) where walk(c, depth + 1, visit) { return true }
    return false
}
func roots() -> [AXUIElement] {
    var all = (value(app, kAXWindowsAttribute) as? [AXUIElement]) ?? []
    if let extras = value(app, "AXExtrasMenuBar") { all.append(extras as! AXUIElement) }
    all += children(app)
    return all
}
func find(_ label: String, roles: [String] = []) -> AXUIElement? {
    var hit: AXUIElement?
    for exact in [true, false] {
        for r in roots() {
            _ = walk(r) { e, _ in
                guard roles.isEmpty || roles.contains(text(e, kAXRoleAttribute)) else { return false }
                guard labels(e).contains(where: { exact ? $0 == label : $0.contains(label) }) else { return false }
                hit = e; return true
            }
            if hit != nil { return hit }
        }
    }
    return nil
}
func press(_ e: AXUIElement) -> Bool {
    AXUIElementPerformAction(e, "AXScrollToVisible" as CFString)
    return AXUIElementPerformAction(e, kAXPressAction as CFString) == .success
}

func typed() -> String {
    for r in roots() {
        var found: String?
        _ = walk(r) { e, _ in
            guard text(e, kAXRoleAttribute) == "AXTextArea" else { return false }
            found = text(e, kAXValueAttribute); return true
        }
        if let found { return found }
    }
    return ""
}
func hotkey(held: Double = 0.03) {
    for down in [true, false] {
        let e = CGEvent(keyboardEventSource: CGEventSource(stateID: .hidSystemState), virtualKey: 49, keyDown: down)
        e?.flags = [.maskCommand, .maskShift]
        e?.post(tap: .cghidEventTap)
        Thread.sleep(forTimeInterval: down ? held : 0.03)
    }
}

switch arguments[2] {
case "hotkey": hotkey()
case "hold": hotkey(held: Double(arguments[3])!)
case "typed":
    // Wait until something is typed here
    let end = Date().addingTimeInterval(Double(arguments[3])!)
    while Date() < end { let now = typed(); if !now.isEmpty { print(now); exit(0) }; Thread.sleep(forTimeInterval: 0.02) }
    print("no text arrived"); exit(1)
case "dump":
    for r in roots() {
        _ = walk(r) { e, d in
            print(String(repeating: "  ", count: d) + text(e, kAXRoleAttribute) + " " + labels(e).joined(separator: " | ").replacingOccurrences(of: "\n", with: "\\n"))
            return false
        }
    }
case "press":
    guard let e = find(arguments[3], roles: ["AXButton", "AXMenuBarItem", "AXMenuItem", "AXMenuButton", "AXPopUpButton", "AXCheckBox"]) else { print("no \(arguments[3])"); exit(1) }
    print("press \(arguments[3]):", press(e))
case "pick":
    guard let popup = find(arguments[3], roles: ["AXPopUpButton", "AXMenuButton"]) else { print("no popup \(arguments[3])"); exit(1) }
    // The menu is modal, so the press only returns once it closes
    DispatchQueue.global().async { _ = press(popup) }
    Thread.sleep(forTimeInterval: 1.2)
    guard let item = find(arguments[4], roles: ["AXMenuItem"]) else { print("no item \(arguments[4])"); exit(1) }
    print("pick \(arguments[4]):", AXUIElementPerformAction(item, kAXPressAction as CFString) == .success)
case "wait":
    let end = Date().addingTimeInterval(Double(arguments[4])!)
    let start = Date()
    while Date() < end {
        if find(arguments[3]) != nil { print(String(format: "saw \"%@\" after %.1f s", arguments[3], Date().timeIntervalSince(start))); exit(0) }
        Thread.sleep(forTimeInterval: 0.1)
    }
    print("never saw \(arguments[3])"); exit(1)
case "scroll":
    // Drag the Settings scroll bar to a fraction of its travel
    var bars: [AXUIElement] = []
    for r in roots() { _ = walk(r) { e, _ in if text(e, kAXRoleAttribute) == "AXScrollBar" { bars.append(e) }; return false } }
    guard let bar = bars.first else { print("no scroll bar"); exit(1) }
    let to = Double(arguments[3])!
    print("scroll \(to):", AXUIElementSetAttributeValue(bar, kAXValueAttribute as CFString, to as CFNumber) == .success, "now", text(bar, kAXValueAttribute))
case "text":
    print(typed())
case "dictated":
    // Press Kalam's hotkey, then time how long the words take to arrive here
    let before = typed()
    let start = Date()
    hotkey()
    while Date().timeIntervalSince(start) < Double(arguments[3])! {
        let now = typed()
        if now != before { print(String(format: "hotkey to text: %.2f s: %@", Date().timeIntervalSince(start), String(now.dropFirst(before.count)))); exit(0) }
        Thread.sleep(forTimeInterval: 0.01)
    }
    print("no text arrived"); exit(1)
case "windows":
    for w in (CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]]) ?? []
    where w[kCGWindowOwnerPID as String] as? Int32 == running.processIdentifier {
        let b = w[kCGWindowBounds as String] as? [String: Double] ?? [:]
        print(w[kCGWindowNumber as String]!, w[kCGWindowLayer as String]!, Int(b["X"] ?? 0), Int(b["Y"] ?? 0), Int(b["Width"] ?? 0), Int(b["Height"] ?? 0))
    }
default: exit(2)
}
