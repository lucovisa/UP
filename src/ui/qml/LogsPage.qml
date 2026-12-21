import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    anchors.fill: parent
    anchors.margins: 16
    spacing: 8

    ScrollView {
        Layout.fill: true

        TextArea {
            readOnly: true
            wrapMode: TextArea.Wrap
            text: upApp.logsText
            color: "#cbd5e1"
            background: Rectangle { color: "#141922"; radius: 6 }
        }
    }
}