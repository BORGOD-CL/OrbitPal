import AppKit
import ApplicationServices
// Capture the focused editor identity at BOOT-down. No synthetic Return or Send.
func attr(_ e: AXUIElement, _ name: String) -> CFTypeRef? {
    var val: CFTypeRef?
    return AXUIElementCopyAttributeValue(e, name as CFString, &val) == .success ? val : nil
}
let bundle = CommandLine.arguments.last=="qoder" ? "com.qoder.app" : "com.openai.codex"
func editor() -> AXUIElement? {
    guard AXIsProcessTrusted(), let a=NSWorkspace.shared.frontmostApplication, a.bundleIdentifier==bundle,
          let object=attr(AXUIElementCreateApplication(a.processIdentifier), kAXFocusedUIElementAttribute),
          CFGetTypeID(object)==AXUIElementGetTypeID() else {return nil}
    let e = object as! AXUIElement
    guard let role=attr(e,kAXRoleAttribute) as? String, role=="AXTextArea" || role=="AXTextField",
          (attr(e,kAXSubroleAttribute) as? String) != "AXSecureTextField" else{return nil}
    let clues=[kAXPlaceholderValueAttribute,kAXDescriptionAttribute,kAXIdentifierAttribute].compactMap {attr(e,$0) as? String}.joined(separator:" ").lowercased()
    let codexLabel = bundle=="com.openai.codex" && role=="AXTextArea" &&
        ["和 Codex 一起工作","Work with Codex"].contains(attr(e,kAXDescriptionAttribute) as? String ?? "")
    guard codexLabel || ["chat","message","prompt","composer","ask","对话","发送消息","提问","输入问题"].contains(where: {clues.contains($0)}) else{return nil}
    return e
}
// Clipboard-only mode never queries a focused editor or writes to an app.
let clipboardOnly = ProcessInfo.processInfo.environment["ORBITPAL_CLIPBOARD_ONLY"] == "1"
let target=clipboardOnly ? nil : editor()
import CoreAudio

func watchInput() -> Bool {
    var device=AudioDeviceID(0)
    var address=AudioObjectPropertyAddress(mSelector:kAudioHardwarePropertyDefaultInputDevice,
        mScope:kAudioObjectPropertyScopeGlobal,mElement:kAudioObjectPropertyElementMain)
    var size=UInt32(MemoryLayout<AudioDeviceID>.size)
    guard AudioObjectGetPropertyData(AudioObjectID(kAudioObjectSystemObject), &address, 0, nil, &size, &device)==noErr else{return false}
    address.mSelector=kAudioObjectPropertyName
    var name:CFString="" as CFString
    size=UInt32(MemoryLayout<CFString>.size)
    let status=withUnsafeMutablePointer(to:&name){AudioObjectGetPropertyData(device,&address,0,nil,&size,$0)}
    return status==noErr && (name as String)=="BSI Watch Mic"
}

func parent(_ el:AXUIElement) -> AXUIElement? {
    guard let obj=attr(el,kAXParentAttribute),CFGetTypeID(obj)==AXUIElementGetTypeID() else{return nil}
    return (obj as! AXUIElement)
}

// Search only a small composer subtree. Never press a generic button or send keys.
func button(_ root:AXUIElement,_ labels:Set<String>) -> AXUIElement? {
    var queue=[root], candidates=[AXUIElement]()
    var index=0
    while index<queue.count {
        let el=queue[index]
        index+=1
        if attr(el,kAXRoleAttribute) as? String=="AXButton" {
            let names=[kAXTitleAttribute,kAXDescriptionAttribute].compactMap{attr(el,$0) as? String}
            if names.contains(where:labels.contains) {candidates.append(el)}
        } else if let children=attr(el,kAXChildrenAttribute) as? [AXUIElement] {
            if children.count+queue.count>60{return nil}
            queue.append(contentsOf:children)
        }
    }
    return candidates.count==1 ? candidates[0] : nil
}
func dictationStart(_ input:AXUIElement) -> (AXUIElement, AXUIElement)? {
    var root=input
    for _ in 0..<5 {
        guard let p=parent(root), let role=attr(p,kAXRoleAttribute) as? String,
              !["AXWebArea","AXWindow","AXApplication"].contains(role) else{return nil}
        root=p
        guard let start=button(root,["Dictate","Start dictation","听写","开始听写"]) else{continue}
        return (root,start)
    }
    return nil
}
if CommandLine.arguments.contains("--diagnose") {
    let front = NSWorkspace.shared.frontmostApplication?.bundleIdentifier == bundle
    let control = target.flatMap(dictationStart) != nil
    print("accessibility=\(AXIsProcessTrusted()) foreground=\(front) composer=\(target != nil) watchDefault=\(watchInput()) dictateButton=\(control)")
    exit(0)
}
func nativeSession(_ input:AXUIElement) -> Bool {
    guard bundle=="com.openai.codex", watchInput(), let app=NSWorkspace.shared.frontmostApplication,
          app.bundleIdentifier==bundle else{return false}
    if let (root,start)=dictationStart(input) {
        guard let focus=editor(), CFEqual(input,focus),
              AXUIElementPerformAction(start,kAXPressAction as CFString) == .success else{return false}
        print("native");fflush(stdout)
        let finish=readLine()=="finish"
        let labels:Set<String>=finish ? ["Stop dictation","停止听写","停止聽寫","Finish dictation","完成听写","结束听写"] : ["Cancel dictation","取消听写"]
        for _ in 0..<10 {
            guard NSWorkspace.shared.frontmostApplication?.processIdentifier==app.processIdentifier else{break}
            // Exact labels only. Never activate "Finish dictation and send".
            if let control=button(root,labels), attr(control,kAXEnabledAttribute) as? Bool != false {
                if AXUIElementPerformAction(control,kAXPressAction as CFString) == .success {
                    print("closed");return true
                }
                break
            }
            usleep(60000)
        }
        print("manual")
        return true
    }
    return false
}
if CommandLine.arguments.contains("--native") {
    if let focused=target, nativeSession(focused){exit(0)}
    print("local");fflush(stdout)
}

guard let text=readLine(), !text.isEmpty else {exit(0)}
if let start=target, let current=editor(), CFEqual(start,current),
   AXUIElementSetAttributeValue(current,kAXSelectedTextAttribute as CFString,text as CFString) == .success {
    print("inserted")
} else {
    NSPasteboard.general.clearContents()
    print(NSPasteboard.general.setString(text,forType:.string) ? "copied" : "empty")
}
