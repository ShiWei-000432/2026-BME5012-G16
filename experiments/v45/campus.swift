import Foundation
import CoreWLAN
if let w=CWWiFiClient.shared().interface(){
 for s in ["SUSTech-802.1X","SUSTech-802.1x"]{
 let list=try w.scanForNetworks(withSSID:Data(s.utf8))
 for n in list {print(s,n.wlanChannel?.channelNumber ?? 0,n.rssiValue,n.supportsSecurity(.wpa2Enterprise))}
 print(s,"count",list.count)
 }
}
