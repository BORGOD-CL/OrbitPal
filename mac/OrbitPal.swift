import AppKit
import ServiceManagement

let defaults=UserDefaults.standard
func tr(_ en:String,_ zh:String)->String{
    Locale.preferredLanguages.first?.hasPrefix("zh")==true ? zh:en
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
final class MenuController:NSObject,NSApplicationDelegate,NSMenuDelegate {
    let item=NSStatusBar.system.statusItem(withLength:NSStatusItem.variableLength)
    let menu=NSMenu()
    let status=NSMenuItem(title:"",action:nil,keyEquivalent:"")
    var platform=defaults.string(forKey:"profile")=="qoder" ? "qoder":"codex"
    var job:Process?
    var state="starting"
    var generation=0
    var partial=""
    var anonymous=defaults.bool(forKey:"anonymous")
    var clipboard=defaults.bool(forKey:"clipboardOnly")
    func applicationDidFinishLaunching(_ notification:Notification){
        menu.delegate=self;item.menu=menu
        try? FileManager.default.createDirectory(at:config,withIntermediateDirectories:true)
        start()
    }
    func setState(_ value:String){
        generation += 1
        state=value
        let name=platform=="qoder" ? "Qoder Desktop":"Codex"
        status.title=name+"   ·   "+title(value)
        let symbol=["online","draft","copied"].contains(value) ? "circle.hexagongrid.fill":value=="recording" ? "waveform":"circle.dotted"
        item.button?.image=NSImage(systemSymbolName:symbol,accessibilityDescription:"OrbitPal")
        item.button?.toolTip="OrbitPal  ·  "+status.title
    }
    func add(_ title:String,_ action:Selector,_ checked:Bool=false){
        let entry=menu.addItem(withTitle:title,action:action,keyEquivalent:"")
        entry.target=self;entry.state=checked ? .on:.off
    }
    func menuNeedsUpdate(_ menu:NSMenu){
        menu.removeAllItems()
        menu.addItem(NSMenuItem(title:"OrbitPal   1.0 RC2",action:nil,keyEquivalent:""))
        menu.addItem(status);menu.addItem(.separator())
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
if CommandLine.arguments.contains("--self-test"){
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
    print("Menu profiles and state transitions OK");exit(0)
}
let app=NSApplication.shared
app.setActivationPolicy(.accessory)
let controller=MenuController()
app.delegate=controller
app.run()
