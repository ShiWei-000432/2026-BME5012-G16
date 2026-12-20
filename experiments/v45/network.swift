import CoreWLAN
if let w=CWWiFiClient.shared().interface(){print("connected",w.interfaceMode().rawValue,"security",w.security().rawValue,"channel",w.wlanChannel()?.channelNumber ?? 0)}
