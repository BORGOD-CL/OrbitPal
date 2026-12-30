import AppKit
import SwiftUI
import ApplicationServices
import ServiceManagement

let defaults=UserDefaults.standard
func tr(_ en:String,_ zh:String)->String{
    let lang=defaults.integer(forKey:"menuLanguage")
    return (lang==2 || (lang==0 && Locale.preferredLanguages.first?.hasPrefix("zh")==true)) ? zh:en
}
let config=FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support/OrbitPal")
let engine=Bundle.main.bundleURL.appendingPathComponent("Contents/Resources/Engine/Engine")
func arguments(_ platform:String,_ clipboard:Bool,_ anonymous:Bool)->[String]{
    var args=[platform,"--status"]
    if clipboard {args.append("--clipboard-only")}
    if platform=="codex" {
        args.append("--codex-hooks")

    }
    if anonymous {args.append("--anonymous")}
    return args
}
func event(_ line:String)->String? {
    if line.hasPrefix("watch connected ") || line.hasPrefix("On reconnect ") {return "online"}
    if line=="Radio connected"{return "radio"}
    if line.hasPrefix("Device missing"){return "missing"}
    if line.hasPrefix("Multiple devices"){return "multiple"}
    if line.hasPrefix("Device timeout"){return "busy"}
    if line.hasPrefix("Voice cancelled"){return "online"}
    if line.hasPrefix("Voice transcribing"){return "transcribing"}
    if line.hasPrefix("Profile mismatch"){return "mismatch"}
    if line.hasPrefix("Bridge unavailable"){return "busy"}
    if line.hasPrefix("Voice route "){return "recording"}
    if line.hasPrefix("Voice status "){
        if line=="Voice status inserted"{return "draft"}
        if line=="Voice status copied"{return "copied"}
        return "failed"
    }
    return nil
}
func title(_ state:String)->String {
    switch state {
    case "radio":return tr("Bluetooth connected","蓝牙已连接")
    case "online":return tr("Connected","已连接")
    case "missing":return tr("Waiting for USB","等待连接 USB")
    case "multiple":return tr("Connect just one board","请只连接一块开发板")
    case "mismatch":return tr("Check firmware selection","请核对固件版本")
    case "busy":return tr("USB unavailable · retrying","串口不可用，正在重连")
    case "transcribing":return tr("Transcribing…","正在转写…")
    case "recording":return tr("Voice input","语音输入中")
    case "draft":return tr("Draft ready","已填入草稿")
    case "copied":return tr("Copied · check input first","已复制，请核对输入框")
    case "failed":return tr("Check speech input","请检查语音输入")
    case "stopped":return tr("Bridge stopped","桥接已停止")
    case "exit":return tr("Check bridge or settings","请检查桥接进程或配置")
    default:return tr("Connecting…","连接中…")
    }
}
func supportsPreview(_ device:String?)->Bool {
    guard let version=device?.split(separator:" ").last else{return false}
    return version=="1.1.0" || version=="1.1-RC1" || version=="1.0.0" || version=="1.0-RC5" || version=="1.0-RC5.1"
}
func deviceInfo(_ line:String)->String? {
    let fields=line.split(separator:" ")
    guard fields.count==4,fields[0]=="Device",fields[1]=="info",let bat=Int(fields[2]),
          (-1...100).contains(bat),fields[3].count<=16 else{return nil}
    let power=bat<0 ? "–" : String(bat)+"%"
    let firmware=fields[3]=="unknown" ? tr("Unknown firmware","固件版本未知") : String(fields[3])
    return "USB   ·   "+power+"   ·   "+firmware
}
func orbitIcon(_ state:String)->NSImage {
    let color:NSColor
    switch state {
    case "online","draft","copied":color = .systemGreen
    case "mismatch","failed","exit":color = .systemRed
    case "recording","transcribing":color = .systemBlue
    case "stopped","missing":color = .secondaryLabelColor
    default:color = .systemOrange
    }
    let icon=NSImage(size:NSSize(width:21,height:20),flipped:false){ _ in
        NSColor.labelColor.setStroke()
        let ring=NSBezierPath(ovalIn:NSRect(x:3,y:2.5,width:15,height:15))
        ring.lineWidth=1.4;ring.stroke()
        color.setFill()
        NSBezierPath(ovalIn:NSRect(x:7,y:6.5,width:7,height:7)).fill()
        NSBezierPath(ovalIn:NSRect(x:14,y:13.5,width:4,height:4)).fill()
        return true
    }
    icon.accessibilityDescription="OrbitPal"
    return icon
}
final class MenuController:NSObject,NSApplicationDelegate,NSMenuDelegate {
    let item=NSStatusBar.system.statusItem(withLength:NSStatusItem.variableLength)
    let menu=NSMenu()
    let status=NSMenuItem(title:"",action:nil,keyEquivalent:"")
    lazy var prefs=PreferencesModel(self)
    var window:NSWindow?
    var input:Pipe?
    @objc func preferences(){
        if window==nil{
            let w=NSWindow(contentViewController:NSHostingController(rootView:SettingsPanel(model:prefs)))
            w.title="OrbitPal"
            w.styleMask=[.titled,.closable,.miniaturizable]
            w.isReleasedWhenClosed=false
            w.center()
            window=w
        }
        NSApp.activate(ignoringOtherApps:true)
        window?.makeKeyAndOrderFront(nil)
    }
    var platform=defaults.string(forKey:"profile")=="qoder" ? "qoder":"codex"
    var device:String?
    var job:Process?
    var state="starting"
    var generation=0
    var partial=""
    var anonymous=defaults.bool(forKey:"anonymous")
    var clipboard=defaults.bool(forKey:"clipboardOnly")
    func applicationDidFinishLaunching(_ notification:Notification){
        signal(SIGPIPE,SIG_IGN)
        menu.delegate=self;item.menu=menu
        try? FileManager.default.createDirectory(at:config,withIntermediateDirectories:true)
        start()
    }
    func setState(_ value:String){
        generation += 1
        state=value
        prefs.objectWillChange.send()
        let name=platform=="qoder" ? "Qoder Desktop":"Codex"
        status.title=name+"   ·   "+title(value)
        if ["missing","multiple","mismatch","busy","stopped","starting","exit"].contains(value){device=nil;prefs.reset()}
        item.button?.image=orbitIcon(value)
        item.button?.toolTip="OrbitPal  ·  "+status.title
    }
    func add(_ title:String,_ action:Selector,_ checked:Bool=false){
        let entry=menu.addItem(withTitle:title,action:action,keyEquivalent:"")
        entry.target=self;entry.state=checked ? .on:.off
    }
    func menuNeedsUpdate(_ menu:NSMenu){
        prefs.checkPermission()
        menu.removeAllItems()
        menu.addItem(NSMenuItem(title:"OrbitPal   1.1 RC1 · 1103",action:nil,keyEquivalent:""))
        menu.addItem(status)
        if let device=device {menu.addItem(NSMenuItem(title:device,action:nil,keyEquivalent:""))}
        add(tr("Settings…","设置…"),#selector(preferences))
        menu.items.last?.keyEquivalent=","
        if !clipboard && prefs.permission=="denied"{
            add(tr("Allow automatic paste…","授权自动填入…"),#selector(accessibilityHelp))
        }
        menu.addItem(.separator())
        menu.addItem(NSMenuItem(title:tr("Match the installed firmware","平台须与设备固件一致"),action:nil,keyEquivalent:""))
        add("Codex",#selector(selectCodex),platform=="codex")
        add("Qoder Desktop",#selector(selectQoder),platform=="qoder")
        menu.addItem(.separator())
        add(job==nil ? tr("Start bridge","启动桥接"):tr("Stop bridge","停止桥接"),#selector(toggle))
        add(tr("Restart bridge","重启桥接"),#selector(restart))
        add(tr("Anonymous task numbers","匿名任务编号"),#selector(numbers),anonymous)
        add(tr("Clipboard only","仅复制，不自动粘贴"),#selector(copyOnly),clipboard)
        add(tr("Open configuration","打开配置目录"),#selector(openConfig))
        let login=SMAppService.mainApp.status
        add(login == .requiresApproval ? tr("Review login item…","审核登录项…"):tr("Open at login","登录时启动"),#selector(auto),login == .enabled)
        menu.addItem(.separator())
        add(tr("Quit OrbitPal","退出 OrbitPal"),#selector(quit))
    }
    func read(_ data:Data){
        partial += String(decoding:data,as:UTF8.self)
        while let i=partial.firstIndex(of:"\n"){
            let line=String(partial[..<i]);partial.removeSubrange(...i)
            if line.hasPrefix("Voice route ") || line=="Voice status inserted" {prefs.pasteReason=""}
            if line.hasPrefix("Paste fallback "){
                switch line {
                case "Paste fallback denied":
                    prefs.permission="denied"
                    prefs.pasteReason=tr("Copied. Allow Accessibility to paste.","已复制。请授权辅助功能以自动填入。")
                case "Paste fallback noeditor":
                    prefs.pasteReason=tr("Copied. Click the chat input before recording.","已复制。录音前请先点一下聊天输入框。")
                case "Paste fallback nomenu":
                    prefs.pasteReason=tr("Copied. Edit → Paste was unavailable.","已复制。当前应用的「编辑 → 粘贴」不可用。")
                case "Paste fallback selection":
                    prefs.pasteReason=tr("Copied. Check the cursor or selection in the chat input.","已复制。请检查聊天框的光标或选区。")
                case "Paste fallback changed":
                    prefs.pasteReason=tr("Clipboard changed. Automatic paste stopped.","剪贴板已发生变化，已停止自动填入。")
                case "Paste fallback unconfirmed":
                    prefs.pasteReason=tr("Check the draft before pasting again. Insertion could not be confirmed.","未能确认是否填入。请先检查草稿，避免重复粘贴。")
                case "Paste fallback moved":
                    prefs.pasteReason=tr("Copied. Focus changed during recording.","已复制。录音期间输入框焦点发生了变化。")
                default:break
                }
                continue
            }
            if prefs.consume(line){continue}
            if let info=deviceInfo(line){device=info;prefs.objectWillChange.send();continue}
            if let value=event(line), !(value=="busy" && state=="mismatch"){
                if value=="online" && line.hasPrefix("watch connected") &&
                    ["recording","transcribing","draft","copied","failed"].contains(state){continue}
                setState(value)
                let stamp=generation
                if ["draft","copied","failed","recording","transcribing"].contains(value){
                    DispatchQueue.main.asyncAfter(deadline:.now()+(value=="recording" || value=="transcribing" ? 32:5)){ [weak self] in
                        if self?.generation==stamp && self?.state==value {self?.setState("online")}
                    }
                }
            }
        }
        if partial.count>4096{partial=""}
    }
    func start(){
        guard job==nil else{return}
        setState("starting");partial=""
        let proc=Process(),pipe=Pipe()
        input=Pipe();proc.standardInput=input
        proc.executableURL=engine
        proc.arguments=arguments(platform,clipboard,anonymous)
        proc.standardOutput=pipe;proc.standardError=FileHandle.nullDevice
        pipe.fileHandleForReading.readabilityHandler={ [weak self,weak proc] h in
            let data=h.availableData
            if data.isEmpty {h.readabilityHandler=nil;return}
            DispatchQueue.main.async { [weak self,weak proc] in
                guard let self,let proc,self.job===proc else{return}
                self.read(data)
            }
        }
        proc.terminationHandler={ [weak self] finished in
            pipe.fileHandleForReading.readabilityHandler=nil
            DispatchQueue.main.async { [weak self] in
                guard let self,self.job===finished else{return}
                self.job=nil;self.setState("exit")
            }
        }
        do {job=proc;try proc.run()}catch{job=nil;setState("exit")}
    }
    func stop(){
        let old=job;job=nil
        if let old,old.isRunning{old.terminate();old.waitUntilExit()}
        setState("stopped")
    }
    @objc func restart(){stop();start()}
    @objc func toggle(){if job==nil{start()}else{stop()}}
    func select(_ name:String){
        guard name != platform else{return}
        platform=name;defaults.set(name,forKey:"profile")
        if job != nil {restart()}else{setState("stopped")}
    }
    @objc func selectCodex(){select("codex")}
    @objc func selectQoder(){select("qoder")}
    @objc func numbers(){
        anonymous.toggle();defaults.set(anonymous,forKey:"anonymous")
        if job != nil{restart()}
    }
    @objc func copyOnly(){
        clipboard.toggle();defaults.set(clipboard,forKey:"clipboardOnly")
        if job != nil{restart()}
    }
    @objc func accessibilityHelp(){
        let alert=NSAlert()
        alert.messageText=tr("Allow automatic paste","允许 OrbitPal 自动填入")
        alert.informativeText=tr("Enable OrbitPal in Privacy & Security → Accessibility, then restart the bridge. You can keep using Clipboard only without granting access.","在「隐私与安全性 → 辅助功能」中启用 OrbitPal，然后重启桥接。若没有找到应用，请用 + 添加当前 OrbitPal.app。仅复制模式无需授权。")
        alert.addButton(withTitle:tr("Open Settings","打开系统设置"))
        alert.addButton(withTitle:tr("Later","稍后"))
        if alert.runModal() == .alertFirstButtonReturn {
            NSWorkspace.shared.activateFileViewerSelecting([Bundle.main.bundleURL])
            if let url=URL(string:"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"){
                NSWorkspace.shared.open(url)
            }
        }
    }
    @objc func openConfig(){NSWorkspace.shared.open(config)}
    @objc func auto(){
        let service=SMAppService.mainApp
        do {
            if service.status == .enabled {try service.unregister()}
            else if service.status == .requiresApproval {SMAppService.openSystemSettingsLoginItems()}
            else {try service.register()}
        } catch { NSAlert(error:error).runModal() }
    }
    @objc func quit(){NSApp.terminate(nil)}
    func applicationWillTerminate(_ notification:Notification){stop()}
}
if CommandLine.arguments.count==3 && CommandLine.arguments[1]=="--radio"{
    let radio=Radio(CommandLine.arguments[2])
    withExtendedLifetime(radio){RunLoop.main.run()}
    exit(0)
}
if CommandLine.arguments.contains("--self-test"){
    precondition(deviceInfo("Device info 99 1.0.0")=="USB   ·   99%   ·   1.0.0")
    precondition(supportsPreview(deviceInfo("Device info 99 1.1.0")))
    precondition(supportsPreview(deviceInfo("Device info 99 1.1-RC1")))
    precondition(supportsPreview(deviceInfo("Device info 99 1.0.0")))
    precondition(supportsPreview(deviceInfo("Device info 99 1.0-RC5.1")))
    precondition(!supportsPreview(deviceInfo("Device info 99 1.0-RC4")) && !supportsPreview(nil))
    precondition(deviceInfo("Device info 201 unknown")==nil)
    precondition(arguments("codex",false,true).contains("--anonymous"))
    precondition(arguments("qoder",true,false)==["qoder","--status","--clipboard-only"])
    precondition(event("Voice status inserted")=="draft")
    precondition(event("Voice cancelled")=="online")
    precondition(event("Voice transcribing")=="transcribing")
    precondition(event("Device timeout")=="busy")
    precondition(event("Profile mismatch")=="mismatch")
    precondition(event("Device missing")=="missing")
    precondition(event("watch connected codex weather saved True")=="online")
    precondition(event("Agent state=idle")==nil)
    precondition(FileManager.default.isExecutableFile(atPath:engine.path))
    _ = NSApplication.shared
    precondition(City.local("江苏省苏州市").first?.slug=="Suzhou")
    precondition(City.local("苏州").count==1 && City.local("suzhou").first?.province=="江苏")
    precondition(City.local("宿州").first?.province=="安徽")
    let sample:[String:Any]=["name":"嘉兴","country_code":"CN","longitude":120.75,"latitude":30.75,"feature_code":"PPLA2"]
    var airport=sample
    airport["feature_code"]="AIRP"
    precondition(City.online([airport,sample],query:"嘉兴").count==1)
    let demo=MenuController()
    demo.setState("online")
    let model=demo.prefs
    precondition(model.consume("Prefs session 0 0 80 1 0 60 1 300 1 1 2 7 1 0 3 Chengdu,3066,10407"))
    precondition(model.consume("Permission allowed") && model.permission=="allowed")
    precondition(model.ready && model.values["bright"]==80 && model.values["city"]==3)
    for i in 0..<8{
        let url=Bundle.main.url(forResource:String(i),withExtension:"png",subdirectory:"Avatars")!
        precondition(NSImage(contentsOf:url) != nil)
        let panel=NSHostingView(rootView:SettingsPanel(model:model,section:i))
        precondition(panel.fittingSize.width==716)
    }
    demo.setState("recording");precondition(!model.ready)
    demo.read(Data("Paste fallback denied\n".utf8))
    precondition(model.permission=="denied" && !model.pasteReason.isEmpty)
    demo.setState("missing");precondition(model.permission=="denied")
    demo.read(Data("Paste fallback moved\n".utf8))
    precondition(model.pasteReason==tr("Copied. Focus changed during recording.","已复制。录音期间输入框焦点发生了变化。"))
    demo.read(Data("Voice status inserted\n".utf8))
    precondition(model.pasteReason.isEmpty)
    demo.setState("missing");precondition(model.values.isEmpty && !model.ready)
    print("Menu profiles and state transitions OK");exit(0)
}
let app=NSApplication.shared
app.setActivationPolicy(.accessory)
let controller=MenuController()
app.delegate=controller
app.run()
