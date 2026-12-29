import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    anchors.fill: parent
    anchors.margins: 16
    spacing: 8

    ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true

        TextArea {
            readOnly: true
            wrapMode: TextArea.Wrap
            text: upApp.logsText
            color: palette.text
            background: Rectangle { color: palette.base; radius: 6 }
        }
    }
}