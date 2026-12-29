import AppKit
import ApplicationServices
// Capture the focused editor identity at BOOT-down. No synthetic Return or Send.
func attr(_ e: AXUIElement, _ name: String) -> CFTypeRef? {
    var val: CFTypeRef?
    return AXUIElementCopyAttributeValue(e, name as CFString, &val) == .success ? val : nil
}
let bundle = CommandLine.arguments.last=="qoder" ? "com.qoder.ide" : "com.openai.codex"
func editor() -> AXUIElement? {
    guard AXIsProcessTrusted(), let a=NSWorkspace.shared.frontmostApplication, a.bundleIdentifier==bundle,
          let object=attr(AXUIElementCreateApplication(a.processIdentifier), kAXFocusedUIElementAttribute),
          CFGetTypeID(object)==AXUIElementGetTypeID() else {return nil}
    let e = object as! AXUIElement
    guard let role=attr(e,kAXRoleAttribute) as? String, role=="AXTextArea" || role=="AXTextField",
          (attr(e,kAXSubroleAttribute) as? String) != "AXSecureTextField" else{return nil}
    let clues=[kAXPlaceholderValueAttribute,kAXDescriptionAttribute,kAXIdentifierAttribute].compactMap {attr(e,$0) as? String}.joined(separator:" ").lowercased()
    guard ["chat","message","prompt","composer","ask","对话","发送消息","提问","输入问题"].contains(where: {clues.contains($0)}) else{return nil}
    return e
}
// Clipboard-only mode never queries a focused editor or writes to an app.
let clipboardOnly = ProcessInfo.processInfo.environment["ORBITPAL_CLIPBOARD_ONLY"] == "1"
let target=clipboardOnly ? nil : editor()
guard let text=readLine(), !text.isEmpty else {exit(0)}
if let start=target, let current=editor(), CFEqual(start,current),
   AXUIElementSetAttributeValue(current,kAXSelectedTextAttribute as CFString,text as CFString) == .success {
    print("inserted")
} else {
    NSPasteboard.general.clearContents()
    print(NSPasteboard.general.setString(text,forType:.string) ? "copied" : "empty")
}
