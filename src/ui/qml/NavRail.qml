import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: "#11161f"
    property int currentIndex: 0
    signal selectIndex(int idx)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        Repeater {
            model: [
                { label: "Серверы", idx: 0 },
                { label: "Маршруты", idx: 1 },
                { label: "Логи", idx: 2 },
                { label: "Ядра", idx: 3 }
            ]

            Button {
                Layout.fillWidth: true
                height: 52
                text: modelData.label
                highlighted: root.currentIndex === modelData.idx
                onClicked: root.selectIndex(modelData.idx)
            }
        }

        Item { Layout.fillHeight: true }
    }
}