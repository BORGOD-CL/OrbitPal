import AppKit
import ApplicationServices
// Probe only the process permission, never the focused field or clipboard.
if CommandLine.arguments.contains("--permission"){
    print(AXIsProcessTrusted() ? "allowed":"denied")
    exit(0)
}
// Capture the focused editor identity at BOOT-down. No synthetic Return or Send.
func attr(_ e: AXUIElement, _ name: String) -> CFTypeRef? {
    var val: CFTypeRef?
    return AXUIElementCopyAttributeValue(e, name as CFString, &val) == .success ? val : nil
}
let bundle = CommandLine.arguments.last=="qoder" ? "com.qoder.app" : "com.openai.codex"
// Qoder 0.6.12 uses an Electron contenteditable inside its chat composer.
// Enable the accessibility tree only for the foreground Qoder process.
func prepareQoderEditor(){
    guard bundle=="com.qoder.app",AXIsProcessTrusted(),
          let app=NSWorkspace.shared.frontmostApplication,app.bundleIdentifier==bundle else{return}
    let root=AXUIElementCreateApplication(app.processIdentifier)
    if attr(root,kAXFocusedUIElementAttribute) == nil {
        guard AXUIElementSetAttributeValue(root,"AXManualAccessibility" as CFString,kCFBooleanTrue) == .success else{return}
        for _ in 0..<12 {
            usleep(40000)
            if !app.isActive || attr(root,kAXFocusedUIElementAttribute) != nil {break}
        }
    }
}
func qoderComposer(_ element:AXUIElement)->Bool{
    func hasClass(_ e:AXUIElement,_ name:String)->Bool{
        (attr(e,"AXDOMClassList") as? [String])?.contains(name)==true
    }
    guard hasClass(element,"loop-rich-editor") else{return false}
    var node=element
    for _ in 0..<6 {
        guard let p=parent(node),attr(p,kAXRoleAttribute) as? String=="AXGroup" else{return false}
        if hasClass(p,"group/chat-composer"){return true}
        node=p
    }
    return false
}
func editor() -> AXUIElement? {
    guard AXIsProcessTrusted(), let a=NSWorkspace.shared.frontmostApplication, a.bundleIdentifier==bundle,
          let object=attr(AXUIElementCreateApplication(a.processIdentifier), kAXFocusedUIElementAttribute),
          CFGetTypeID(object)==AXUIElementGetTypeID() else {return nil}
    let e = object as! AXUIElement
    guard let role=attr(e,kAXRoleAttribute) as? String, role=="AXTextArea" || role=="AXTextField",
          (attr(e,kAXSubroleAttribute) as? String) != "AXSecureTextField" else{return nil}
    if bundle=="com.qoder.app" {
        return role=="AXTextArea" && qoderComposer(e) ? e:nil
    }
    let clues=[kAXPlaceholderValueAttribute,kAXDescriptionAttribute,kAXIdentifierAttribute].compactMap {attr(e,$0) as? String}.joined(separator:" ").lowercased()
    let codexLabel = bundle=="com.openai.codex" && role=="AXTextArea" &&
        ["和 Codex 一起工作","Work with Codex"].contains(attr(e,kAXDescriptionAttribute) as? String ?? "")
    guard codexLabel || ["chat","message","prompt","composer","ask","对话","发送消息","提问","输入问题"].contains(where: {clues.contains($0)}) else{return nil}
    return e
}
// Clipboard-only mode never queries a focused editor or writes to an app.
let clipboardOnly = ProcessInfo.processInfo.environment["ORBITPAL_CLIPBOARD_ONLY"] == "1"
if CommandLine.arguments.contains("--test-selection"){
    let ghost=CFRange(location:1,length:0)
    let result=expectedDraft("",ghost,"草稿")
    if bundle=="com.qoder.app"{precondition(result=="草稿")}else{precondition(result==nil)}
    precondition(expectedDraft("",CFRange(location:2,length:0),"x")==nil)
    precondition(expectedDraft("",CFRange(location:1,length:1),"x")==nil)
    precondition(expectedDraft("a",CFRange(location:2,length:0),"x")==nil)
    precondition(expectedDraft("a",ghost,"x")=="ax")
    precondition(expectedDraft("\n",ghost,"x")=="\nx")
    precondition(expectedDraft("🐥",CFRange(location:0,length:2),"x")=="x")
    print("Selection checks OK",bundle)
    exit(0)
}
if !clipboardOnly{prepareQoderEditor()}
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
// Codex uses a rich-text composer. AXSelectedText can report success without
// updating its document. Use the app's own Edit > Paste, never a global key.
func pasteItem() -> AXUIElement? {
    guard let app=NSWorkspace.shared.frontmostApplication, app.bundleIdentifier==bundle,
          let bar=attr(AXUIElementCreateApplication(app.processIdentifier),kAXMenuBarAttribute),
          CFGetTypeID(bar)==AXUIElementGetTypeID() else{return nil}
    func children(_ e:AXUIElement) -> [AXUIElement] {
        attr(e,kAXChildrenAttribute) as? [AXUIElement] ?? []
    }
    var items=[AXUIElement]()
    for edit in children(bar as! AXUIElement) where ["Edit","编辑","編輯"].contains(attr(edit,kAXTitleAttribute) as? String ?? "") {
        for menu in children(edit) {
            for item in children(menu) {
                guard ["Paste","粘贴","貼上"].contains(attr(item,kAXTitleAttribute) as? String ?? ""),
                      (attr(item,"AXMenuItemCmdChar") as? String)?.uppercased()=="V",
                      attr(item,"AXMenuItemCmdModifiers") as? Int == 0,
                      attr(item,kAXEnabledAttribute) as? Bool == true else{continue}
                items.append(item)
            }
        }
    }
    return items.count==1 ? items[0] : nil
}

func copyDraft(_ text:String, to board:NSPasteboard) -> Int? {
    board.clearContents()
    guard board.setString(text,forType:.string) else{return nil}
    return board.changeCount
}
func expectedDraft(_ original:String, _ selection:CFRange, _ text:String) -> String? {
    // Qoder 0.6.12 can expose an empty contenteditable with AX range (1,0)
    // after deletion. Only adjust the prediction, never the actual selection.
    if bundle=="com.qoder.app",original.isEmpty,selection.location==1,selection.length==0{return text}
    let s=original as NSString
    guard selection.location>=0,selection.length>=0,selection.location<=s.length,
          selection.length<=s.length-selection.location else{return nil}
    return s.replacingCharacters(in:NSRange(location:selection.location,length:selection.length),with:text)
}
func deliverDraft(_ text:String) -> String {
    let board=NSPasteboard.general
    guard let version=copyDraft(text,to:board) else{return "empty"}
    if clipboardOnly{return "copied"}
    guard AXIsProcessTrusted() else{return "denied"}
    guard let start=target else{return "noeditor"}
    guard let current=editor(), CFEqual(start,current) else{return "moved"}
    guard let item=pasteItem() else{return "nomenu"}
    guard attr(current,kAXRoleAttribute) as? String=="AXTextArea",
          let before=attr(current,kAXValueAttribute) as? String,
          let selected=attr(current,kAXSelectedTextRangeAttribute),
          CFGetTypeID(selected)==AXValueGetTypeID() else{return "selection"}
    var range=CFRange()
    guard AXValueGetValue(selected as! AXValue,.cfRange,&range),
          let expected=expectedDraft(before,range,text), expected != before else{return "selection"}
    guard let focus=editor(), CFEqual(focus,start) else{return "moved"}
    guard board.changeCount==version else{return "changed"}
    guard AXUIElementPerformAction(item,kAXPressAction as CFString) == .success else{return "unconfirmed"}
    // Wait for the editor to commit the paste. Never retry an uncertain paste.
    for _ in 0..<12 {
        usleep(60000)
        guard let focus=editor(),CFEqual(start,focus) else{break}
        if attr(focus,kAXValueAttribute) as? String == expected {return "inserted"}
    }
    return "unconfirmed"
}

if CommandLine.arguments.contains("--diagnose") {
    let front = NSWorkspace.shared.frontmostApplication?.bundleIdentifier == bundle
    let control = target.flatMap(dictationStart) != nil
    print("accessibility=\(AXIsProcessTrusted()) foreground=\(front) composer=\(target != nil) watchDefault=\(watchInput()) dictateButton=\(control) pasteMenu=\(pasteItem() != nil)")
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
print(deliverDraft(text))
