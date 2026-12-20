import AppKit
import SwiftUI
import WebKit

let app = NSApplication.shared
precondition(app.setActivationPolicy(.accessory))
// Start as an accessory so an existing manager ignores the launch.
if CommandLine.arguments[1] == "regular" {
    Thread.sleep(forTimeInterval: 0.6)
    precondition(app.setActivationPolicy(.regular))
}
let windows = (0..<3).map { index -> NSWindow in
    let rect = NSRect(x: 100 + index * 40, y: 180, width: 460, height: 320)
    let window = NSWindow(contentRect: rect, styleMask: [.titled, .closable, .resizable, .miniaturizable],
                          backing: .buffered, defer: false)
    switch CommandLine.arguments[1] {
    case "swiftui":
        let content = Text("Orbit").frame(minWidth: 240, maxWidth: .infinity,
                                           minHeight: 160, maxHeight: .infinity)
        window.contentView = NSHostingView(rootView: content)
    case "webkit":
        let web = WKWebView(frame: rect)
        web.loadHTMLString("<h1>Orbit</h1>", baseURL: nil)
        window.contentView = web
    default:
        window.contentView = NSTextView(frame: rect)
    }
    window.isReleasedWhenClosed = false
    window.title = ProcessInfo.processInfo.environment["FIXTURE_ID"]!
    window.minSize = NSSize(width: 240, height: 160)
    window.alphaValue = 0.02
    window.ignoresMouseEvents = true
    window.orderFront(nil)
    return window
}
app.run()
