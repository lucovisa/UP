import QtQuick
import QtQuick.Controls

ComboBox {
    property string currentMode: "Sing-box"
    signal modeSelected(string mode)

    model: ["Прокси", "TUN", "Xray TUN", "Sing-box", "tun2proxy"]
    currentIndex: Math.max(0, model.indexOf(currentMode))
    onActivated: modeSelected(currentText)
}