import Foundation
import CoreBluetooth

// A child of the local bridge. Only binary notification data goes to stdout.
final class Radio: NSObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    private let service=CBUUID(string:"7B1F0001-8C2D-4E6A-9F3B-2A5C8D0E1F01")
    private let rx=CBUUID(string:"7B1F0002-8C2D-4E6A-9F3B-2A5C8D0E1F01")
    private let tx=CBUUID(string:"7B1F0003-8C2D-4E6A-9F3B-2A5C8D0E1F01")
    private let target:String
    private var central:CBCentralManager!
    private var link:CBPeripheral?
    private var writer:CBCharacteristic?
    private var queue=[Data]()
    private var seq:UInt16=0
    private var buffer=Data()
    init(_ id:String){
        target="OP-"+id
        super.init()
        central=CBCentralManager(delegate:self,queue:.main)
        FileHandle.standardInput.readabilityHandler={ [weak self] f in
            let data=f.availableData
            if data.isEmpty {exit(0)}
            DispatchQueue.main.async {self?.input(data)}
        }
    }
    func centralManagerDidUpdateState(_ c:CBCentralManager){
        switch c.state {
        case .poweredOn:c.scanForPeripherals(withServices:[service])
        case .unknown,.resetting:break
        default:exit(2)
        }
    }
    func centralManager(_ c:CBCentralManager,didDiscover p:CBPeripheral,advertisementData ad:[String:Any],rssi:NSNumber){
        guard link==nil,ad[CBAdvertisementDataLocalNameKey] as? String == target else{return}
        link=p;c.stopScan();p.delegate=self;c.connect(p)
    }
    func centralManager(_ c:CBCentralManager,didConnect p:CBPeripheral){p.discoverServices([service])}
    func centralManager(_ c:CBCentralManager,didFailToConnect p:CBPeripheral,error:Error?){exit(3)}
    func centralManager(_ c:CBCentralManager,didDisconnectPeripheral p:CBPeripheral,error:Error?){exit(4)}
    func peripheral(_ p:CBPeripheral,didDiscoverServices error:Error?){
        guard let s=p.services?.first(where:{$0.uuid==service}) else{exit(5)}
        p.discoverCharacteristics([rx,tx],for:s)
    }
    func peripheral(_ p:CBPeripheral,didDiscoverCharacteristicsFor s:CBService,error:Error?){
        guard let chars=s.characteristics,let notify=chars.first(where:{$0.uuid==tx}),
              let out=chars.first(where:{$0.uuid==rx}) else{exit(6)}
        writer=out;p.setNotifyValue(true,for:notify)
    }
    func peripheral(_ p:CBPeripheral,didUpdateNotificationStateFor c:CBCharacteristic,error:Error?){
        guard c.isNotifying else {exit(7)}
        FileHandle.standardOutput.write(Data("RADIO_READY\n".utf8))
    }
    func peripheral(_ p:CBPeripheral,didUpdateValueFor c:CBCharacteristic,error:Error?){
        guard c.uuid==tx,let bytes=c.value,error==nil else{exit(8)}
        FileHandle.standardOutput.write(bytes)
    }
    private func input(_ data:Data){
        buffer.append(data)
        while let end=buffer.firstIndex(of:10){
            guard let p=link,writer != nil else{exit(9)}
            let msg=Data(buffer[..<end]);buffer.removeSubrange(...end)
            let size=min(240,p.maximumWriteValueLength(for:.withResponse)-4)
            guard size>0,!msg.isEmpty,msg.count<=size*8,queue.count<32 else{exit(10)}
            seq &+= 1
            let start=queue.isEmpty
            for i in stride(from:0,to:msg.count,by:size){
                var part=Data([UInt8(seq&255),UInt8(seq>>8),UInt8(i/size),UInt8((msg.count+size-1)/size)])
                part.append(msg[i..<min(i+size,msg.count)])
                queue.append(part)
            }
            if start{send()}
        }
        if buffer.count>4096{exit(11)}
    }
    func peripheral(_ p:CBPeripheral,didWriteValueFor c:CBCharacteristic,error:Error?){
        guard error==nil,!queue.isEmpty else{exit(12)}
        queue.removeFirst();send()
    }
    private func send(){
        if let bytes=queue.first,let c=writer{link?.writeValue(bytes,for:c,type:.withResponse)}
    }
}
