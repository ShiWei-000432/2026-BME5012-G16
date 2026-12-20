import Foundation
import CoreWLAN
if let w=CWWiFiClient.shared().interface(),let name=w.ssid(){
 let n=try w.scanForNetworks(withName:name)
 print("current SSID matching networks",n.count,"2.4GHz channels",n.compactMap{$0.wlanChannel?.channelNumber}.filter{$0<=14})
}else{print("SSID unavailable")}
