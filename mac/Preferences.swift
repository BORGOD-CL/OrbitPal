import SwiftUI
import ApplicationServices
import ServiceManagement

final class PreferencesModel:ObservableObject {
    unowned let host:MenuController
    init(_ host:MenuController){self.host=host}
    let keys="lang bright usb battery wait anim off breath eco volume alerts quiet theme city".split(separator:" ").map(String.init)
    @Published var values=[String:Int]()
    @Published var notice=""
    @Published var forecast=""
    @Published var waiting=false
    var token="",place=""
    var stamp=Date.distantPast
    var request=0
    var busy:Bool {["recording","transcribing"].contains(host.state)}
    var ready:Bool {!token.isEmpty && stamp.timeIntervalSinceNow > -8 && !busy && !waiting}
    func reset(){
        token="";values=[:];waiting=false;notice="";forecast="";place=""
    }
    func consume(_ line:String)->Bool {
        if line.hasPrefix("Weather unavailable"){forecast=tr("Network unavailable. Retrying later.","天气获取失败，稍后重试");return true}
        if line.hasPrefix("Forecast "){
            forecast=line=="Forecast saved" ? tr("7 days saved on device","七日天气已保存到设备") :
                line=="Forecast request" ? tr("Refreshing…","正在获取…"):tr("Disabled in weather.json","weather.json 已停用天气")
            return true
        }
        guard line.hasPrefix("Prefs ") else{return false}
        let parts=line.split(separator:" ").map(String.init)
        guard parts.count==18,let ack=Int(parts[2]) else{return true}
        let nums=parts[3...16].compactMap(Int.init)
        guard nums.count==keys.count else{return true}
        let data=Dictionary(uniqueKeysWithValues:zip(keys,nums))
        if !values.isEmpty && (values["city"] != data["city"] || place != parts[17]){forecast=""}
        place=parts[17];stamp=Date();token=parts[1]
        values=data
        if ack != 0 {waiting=false;notice=ack==1 ? tr("Applied","已应用"):tr("Rejected. Try again.","未应用，请重试")}
        return true
    }
    func send(_ command:String){
        guard ready,let handle=host.input?.fileHandleForWriting else{return}
        do {
            try handle.write(contentsOf:Data((token+" "+command+"\n").utf8))
            if command=="sync"{forecast=tr("Requesting…","请求中…");return}
            waiting=true;request+=1
            let n=request
            notice=tr("Applying…","正在应用…")
            DispatchQueue.main.asyncAfter(deadline:.now()+6){[weak self] in
                guard let self,self.request==n,self.waiting else{return}
                self.waiting=false;self.notice=tr("No confirmation","未收到确认")
            }
        } catch {reset()}
    }
}

struct SettingsPanel:View {
    @ObservedObject var model:PreferencesModel
    @State private var tab:Int
    init(model:PreferencesModel,section:Int=0){
        self.model=model
        _tab=State(initialValue:section)
    }
    @State private var light:Double?
    @State private var query=""
    @State private var results=[String:String]()
    @State private var searchStatus=""
    @State private var searchID=UUID()
    @AppStorage("menuLanguage") private var language=0
    private var host:MenuController {model.host}
    private let icons=["gearshape","sun.max","speaker.wave.2","cloud.sun","waveform","checklist","face.smiling","info.circle"]
    private var sections:[String]{[tr("General","通用"),tr("Display","显示"),tr("Sounds","声音"),tr("Weather","天气"),tr("Voice","语音"),tr("Tasks","任务"),tr("Character","角色"),tr("About","关于")]}
    private func value(_ key:String)->Int {model.values[key] ?? 0}
    private func toggle(_ key:String,_ name:String,_ bit:Int?=nil)->some View {
        Toggle(name,isOn:Binding(get:{
            if let bit{return value("alerts") & (1<<bit) != 0}
            return value(key)==1
        },set:{model.send(key+"="+($0 ? "1":"0"))})).toggleStyle(.switch)
    }
    private func choice(_ key:String,_ name:String,_ options:[Int:String])->some View {
        Picker(name,selection:Binding(get:{value(key)},set:{model.send(key+"="+String($0))})){
            ForEach(options.keys.sorted(),id:\.self){i in Text(options[i]!).tag(i)}
        }.pickerStyle(.menu)
    }
    private func note(_ text:String)->some View {Text(text).font(.callout).foregroundStyle(.secondary).fixedSize(horizontal:false,vertical:true)}
    var body:some View {
        HStack(spacing:0){
            VStack(alignment:.leading,spacing:5){
                Label("OrbitPal",systemImage:"circle.hexagongrid.circle.fill").font(.title2.bold()).padding(.bottom,18)
                ForEach(0..<8,id:\.self){i in
                    Button{tab=i}label:{
                        Label(sections[i],systemImage:icons[i]).frame(maxWidth:.infinity,alignment:.leading).padding(9).contentShape(Rectangle())
                    }.buttonStyle(.plain).background(tab==i ? Color.accentColor.opacity(0.18):Color.clear,in:RoundedRectangle(cornerRadius:9))
                }
                Spacer()
                note(host.status.title)
                note("1.0 RC4")
            }.padding(16).frame(width:180).background(.thinMaterial)
            Divider()
            VStack(alignment:.leading,spacing:0){
                HStack{
                    Text(sections[tab]).font(.title2.bold())
                    Spacer()
                    note(host.device ?? title(host.state))
                }.padding([.top,.horizontal],20)
                Form{
                    if [0,4,5,7].contains(tab){local.disabled(model.busy || model.waiting)}
                    if [0,1,2,3,6].contains(tab){
                        if model.values.isEmpty {Section{note(tr("Connect an OrbitPal RC4 with matching firmware.","请连接与所选平台匹配的 RC4 设备。"))}}
                        else {device.disabled(!model.ready)}
                    }
                }.formStyle(.grouped)
                if [0,1,2,3,6].contains(tab) && !model.values.isEmpty{
                    Divider()
                    HStack{
                        Circle().fill(model.ready ? .green:.orange).frame(width:7,height:7)
                        note(model.ready ? tr("USB · Changes apply immediately","USB · 修改后立即应用"):tr("Waiting for device","等待设备响应"))
                        Spacer();note(model.notice)
                    }.padding(14)
                }
            }.frame(maxWidth:.infinity)
        }.frame(width:716,height:526)
        .onReceive(Timer.publish(every:2,on:.main,in:.common).autoconnect()){_ in model.objectWillChange.send()}
    }
    @ViewBuilder private var local:some View {
        switch tab{
        case 0:
            Section("Mac"){
                Picker(tr("Language","菜单语言"),selection:$language){
                    Text(tr("System","跟随系统")).tag(0);Text("English").tag(1);Text("简体中文").tag(2)
                }.onChange(of:language){_,_ in host.setState(host.state)}
                Toggle(tr("Open at login","登录时启动"),isOn:Binding(get:{SMAppService.mainApp.status == .enabled},set:{_ in host.auto()})).toggleStyle(.switch)
                Picker(tr("Platform","平台"),selection:Binding(get:{host.platform},set:{host.select($0)})){
                    Text("Codex").tag("codex");Text("Qoder Desktop").tag("qoder")
                }
                note(tr("Switching restarts the bridge. Match the firmware already installed.","切换平台会重启桥接，设备固件保持不变。请选择已烧录的平台。"))
            }
        case 4:
            Section{
                Toggle(tr("Clipboard only","仅复制到剪贴板"),isOn:Binding(get:{host.clipboard},set:{_ in host.copyOnly()})).toggleStyle(.switch)
                note(tr("Automatic paste keeps a clipboard copy. Messages are never sent automatically.","自动填入时也会保留剪贴板副本，消息需手动发送。"))
                LabeledContent(tr("Accessibility","辅助功能"),value:AXIsProcessTrusted() ? tr("Allowed","已授权"):tr("Not granted","未授权"))
                if !AXIsProcessTrusted(){Button(tr("Review permissions…","查看授权步骤…")){host.accessibilityHelp()}}
            }
        case 5:
            Section{
                Toggle(tr("Anonymous task numbers","使用匿名任务编号"),isOn:Binding(get:{host.anonymous},set:{_ in host.numbers()})).toggleStyle(.switch)
                note(tr("Off shows session titles. Enable this when sharing your desk.","默认显示会话标题。开启后以编号代替标题，适合共享办公环境。"))
            }
        default:
            Section{
                LabeledContent("OrbitPal",value:"1.0 RC4")
                LabeledContent(tr("Bridge","桥接"),value:host.status.title)
                LabeledContent(tr("Device","设备"),value:host.device ?? "—")
                Link("GitHub · OrbitPal",destination:URL(string:"https://github.com/BORGOD-CL/OrbitPal")!)
                Button(tr("Open configuration","打开配置目录")){host.openConfig()}
            }
        }
    }
    @ViewBuilder private var device:some View {
        switch tab {
        case 0:
            Section(tr("Device","设备")){choice("lang",tr("Language","显示语言"),[0:"English",1:"简体中文"])}
        case 1:
            Section{
                LabeledContent(tr("Brightness","亮度")){
                    Slider(value:Binding(get:{light ?? Double(value("bright"))},set:{light=$0}),in:1...100,step:1){editing in
                        if !editing,let n=light{model.send("bright="+String(Int(n)));light=nil}
                    }.frame(width:190)
                    Text("\(Int(light ?? Double(value("bright"))))%").monospacedDigit().frame(width:46)
                }
                toggle("usb",tr("Always on with USB","USB 供电时常亮"))
                toggle("battery",tr("Always on above 20% battery","电池电量高于 20% 时常亮"))
                toggle("eco",tr("Battery saver","电池省电"))
            }
            Section(tr("When always-on is off","关闭常亮时")){
                choice("wait",tr("Idle after","进入待机"),[30:"30 s",60:"60 s",120:"120 s"])
                toggle("anim",tr("Animated standby","待机动画"))
                choice("off",tr("Standby duration","待机后熄屏"),[60:"1 min",300:"5 min",600:"10 min"]).disabled(value("anim")==0)
            }
            Section{toggle("breath",tr("Status animation","状态动画"))}
        case 2:
            Section{
                choice("volume",tr("Volume","音量"),[0:tr("Mute","静音"),1:tr("Soft","轻声"),2:tr("Standard","标准")])
                toggle("quiet",tr("Quiet hours · 22:00–08:00","夜间静音 · 22:00–08:00"))
                note(tr("The device stays silent while the display is off.","屏幕熄灭时所有提示音静音。"))
            }
            Section(tr("Alerts","事件提示")){
                toggle("done",tr("Completed","任务完成"),0)
                toggle("review",tr("Needs review","等待确认"),1)
                toggle("fail",tr("Failed","任务失败"),2)
                toggle("release",tr("Mic released","录音结束"),3)
            }
        case 3:weather
        default:
            Section{
                LazyVGrid(columns:Array(repeating:GridItem(.flexible()),count:4),spacing:16){
                    ForEach(0..<8,id:\.self){i in
                        Button{model.send("theme=\(i)")}label:{
                            VStack{
                                if let url=Bundle.main.url(forResource:String(i),withExtension:"png",subdirectory:"Avatars"),let img=NSImage(contentsOf:url){
                                    Image(nsImage:img).resizable().frame(width:240,height:240).offset(y:56).frame(width:78,height:78).clipShape(Circle())
                                        .overlay(Circle().stroke(value("theme")==i ? Color.accentColor:Color.clear,lineWidth:3))
                                }
                                Text(["Q达鸭","大富翁","蔡小包","娜美","BSI-曦","预小助","章小鱼","flops"][i])
                            }.padding(4)
                        }.buttonStyle(.plain).accessibilityAddTraits(value("theme")==i ? .isSelected:[])
                    }
                }
            }
        }
    }
    private var cities:[Int:String]{
        var c=[0:tr("Follow Mac","跟随电脑"),1:tr("Hangzhou","杭州"),2:tr("Beijing","北京")]
        if value("city")==3{c[3]=String(model.place.prefix(while:{$0 != ","}))}
        return c
    }
    @ViewBuilder private var weather:some View{
        Section{
            choice("city",tr("City","城市"),cities)
            HStack{
                Button(tr("Sync now","立即同步")){model.send("sync")}
                note(model.forecast)
            }
            note(tr("Seven days · refreshed every 6 hours and at midnight (UTC+8).","七日预报 · 北京时间每 6 小时和午夜刷新。"))
        }
        Section(tr("Find a city in China","搜索国内城市")){
            HStack{
                TextField(tr("City name or pinyin","城市名或拼音"),text:$query).onSubmit(search)
                Button(tr("Search","搜索"),action:search).disabled(query.isEmpty)
            }
            if !searchStatus.isEmpty{note(searchStatus)}
            ForEach(results.keys.sorted(),id:\.self){name in
                LabeledContent(name){Button(tr("Use","使用")){if let command=results[name]{model.send(command)}}}
            }
            note(tr("Other searches go to Open-Meteo. No GPS access. Custom names appear in Latin letters.","内置城市以外的搜索词会发送至 Open-Meteo。无需定位，自选城市在设备上显示拉丁字母。"))
        }
    }
    private func search(){
        let text=query.trimmingCharacters(in:.whitespacesAndNewlines)
        guard !text.isEmpty else{return}
        let id=UUID();searchID=id;results=[:];searchStatus=""
        let local=["杭州 Hangzhou":"city=1","北京 Beijing":"city=2","上海 Shanghai":"place=Shanghai,3123,12147","广州 Guangzhou":"place=Guangzhou,2313,11326","深圳 Shenzhen":"place=Shenzhen,2254,11406","成都 Chengdu":"place=Chengdu,3066,10407","南京 Nanjing":"place=Nanjing,3206,11880","武汉 Wuhan":"place=Wuhan,3059,11431"]
        results=local.filter{$0.key.localizedCaseInsensitiveContains(text)}
        guard results.isEmpty else{return}
        var parts=URLComponents(string:"https://geocoding-api.open-meteo.com/v1/search?count=8&language=en&format=json&countryCode=CN")!
        parts.queryItems?.append(URLQueryItem(name:"name",value:text))
        guard let url=parts.url else{return}
        searchStatus=tr("Searching…","搜索中…")
        Task { @MainActor in
            do {
                let (data,_)=try await URLSession.shared.data(for:URLRequest(url:url,timeoutInterval:10))
                guard searchID==id else{return}
                let json=try JSONSerialization.jsonObject(with:data) as? [String:Any]
                for row in json?["results"] as? [[String:Any]] ?? []{
                    guard row["country_code"] as? String=="CN",let name=row["name"] as? String,
                          let x=row["latitude"] as? Double,let y=row["longitude"] as? Double,
                          (3...54).contains(x),(73...136).contains(y) else{continue}
                    let slug=name.folding(options:.diacriticInsensitive,locale:nil).filter{$0.isASCII && ($0.isLetter || $0.isNumber)}
                    guard !slug.isEmpty else{continue}
                    let a=Int((x*100).rounded()),b=Int((y*100).rounded())
                    results["\(name) · \(row["admin1"] as? String ?? "") (\(x.formatted(.number.precision(.fractionLength(2)))), \(y.formatted(.number.precision(.fractionLength(2)))))"]="place=\(slug.prefix(14)),\(a),\(b)"
                }
                searchStatus=results.isEmpty ? tr("No match. Try pinyin.","没有匹配城市，请尝试拼音。"):""
            }catch{if searchID==id{searchStatus=tr("Search unavailable","网络搜索不可用")}}
        }
    }
}
