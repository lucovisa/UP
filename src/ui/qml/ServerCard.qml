import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    property string title: ""
    property string transportHint: ""
    property int latencyMs: -1

    height: 62
    radius: 8
    color: "#171d28"
    border.color: "#263042"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Text {
                text: title
                color: "#f1f5f9"
                font.pixelSize: 14
                font.bold: true
                elide: Text.ElideRight
            }

            Text {
                text: transportHint
                color: "#94a3b8"
                font.pixelSize: 12
                elide: Text.ElideRight
            }
        }

        Text {
            text: latencyMs >= 0 ? (latencyMs + " ms") : "--"
            color: latencyMs >= 0 ? "#38bdf8" : "#64748b"
            font.pixelSize: 13
        }
    }
}