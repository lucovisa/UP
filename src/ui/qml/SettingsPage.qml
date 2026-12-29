import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    anchors.fill: parent
    anchors.margins: 16
    spacing: 12

    Label {
        text: "Обновление внешних ядер без пересборки UI"
        color: palette.text
        font.pixelSize: 15
    }

    ComboBox {
        id: corePicker
        Layout.fillWidth: true
        model: ["xray", "sing-box"]
    }

    TextField { id: coreUrl; Layout.fillWidth: true; placeholderText: "URL релиза ядра" }
    TextField { id: coreSha; Layout.fillWidth: true; placeholderText: "SHA256 hex" }

    Button {
        text: "Скачать и проверить"
        onClicked: upApp.updateCoreBinary(corePicker.currentText, coreUrl.text, coreSha.text)
    }

    Item { Layout.fillHeight: true }
}