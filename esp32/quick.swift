import Foundation
import CoreBluetooth
import CoreWLAN
class Probe:NSObject,CBCentralManagerDelegate,CBPeripheralDelegate {
 var manager:CBCentralManager!
 var radio:CBPeripheral?
 let service=CBUUID(string:"AC180000-4F53-4323-A5BF-BA1501010101")
 let status=CBUUID(string:"AC180003-4F53-4323-A5BF-BA1501010101")
 func centralManager(_ central:CBCentralManager,didDisconnectPeripheral peripheral:CBPeripheral,error:Error?){print("BLE dropped") }
 func centralManagerDidUpdateState(_ central:CBCentralManager){
 print("BLE state",central.state.rawValue)
 if central.state == .poweredOn {central.scanForPeripherals(withServices:[service])}
 }
 func centralManager(_ central:CBCentralManager,didDiscover peripheral:CBPeripheral,advertisementData:[String:Any],rssi RSSI:NSNumber){
 print("BLE advertised",advertisementData[CBAdvertisementDataLocalNameKey] as? String ?? "absent","device",peripheral.name ?? "absent",RSSI)
 central.stopScan();radio=peripheral;peripheral.delegate=self;central.connect(peripheral)
 }
 func centralManager(_ central:CBCentralManager,didConnect peripheral:CBPeripheral){peripheral.discoverServices([service])}
 func peripheral(_ peripheral:CBPeripheral,didDiscoverServices error:Error?){
 for s in peripheral.services ?? [] {peripheral.discoverCharacteristics([status],for:s)}
 }
 func peripheral(_ peripheral:CBPeripheral,didDiscoverCharacteristicsFor service:CBService,error:Error?){
 for c in service.characteristics ?? []{peripheral.setNotifyValue(true,for:c)}
 }
 func peripheral(_ peripheral:CBPeripheral,didUpdateValueFor characteristic:CBCharacteristic,error:Error?){
 if let data=characteristic.value,data.count==20{
 let values=(0..<10).map{i in Int(data[i*2])+Int(data[i*2+1])*256}
 print(values.map(String.init).joined(separator:","))
 }

 }
}
let probe=Probe()
probe.manager=CBCentralManager(delegate:probe,queue:nil)
RunLoop.main.run(until:Date().addingTimeInterval(16))
