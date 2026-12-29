import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    anchors.fill: parent
    anchors.margins: 16
    spacing: 12

    Label {
        text: "Обновление гео-баз с проверкой SHA-256"
        color: palette.text
        font.pixelSize: 15
    }

    TextField { id: geoName; Layout.fillWidth: true; placeholderText: "Имя файла например geoip.dat" }
    TextField { id: geoUrl; Layout.fillWidth: true; placeholderText: "URL базы" }
    TextField { id: geoSha; Layout.fillWidth: true; placeholderText: "SHA256 hex" }

    Button {
        text: "Обновить базу"
        onClicked: upApp.updateGeoAsset(geoName.text, geoUrl.text, geoSha.text)
    }

    Item { Layout.fillHeight: true }
}