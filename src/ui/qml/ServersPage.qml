import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    anchors.fill: parent
    anchors.margins: 16
    spacing: 12

    property string subUrl: ""
    property string pingHost: "1.1.1.1"
    property int pingPort: 443

    RowLayout {
        Layout.fillWidth: true
        spacing: 8

        TextField {
            id: searchField
            Layout.fillWidth: true
            placeholderText: "Поиск по серверам"
            text: upApp.filterText
            onTextEdited: {
                if (upApp.filterText !== text) {
                    upApp.filterText = text
                }
            }
        }

        Button {
            text: "Пинг"
            onClicked: upApp.pingAll(pingHost, pingPort)
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8

        TextField {
            Layout.fillWidth: true
            placeholderText: "URL подписки или сырой JSON"
            onTextChanged: subUrl = text
        }

        Button {
            text: "Загрузить"
            onClicked: {
                if (subUrl.startsWith("http")) {
                    upApp.fetchSubscription(subUrl)
                } else {
                    upApp.importSubscriptionPayload(subUrl)
                }
            }
        }
    }

    ListView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 8
        model: upApp.serversModel

        delegate: ServerCard {
            width: ListView.view ? ListView.view.width : 0
            title: model.title
            transportHint: model.transportHint
            latencyMs: model.latencyMs
            visible: upApp.filterText.length === 0 ||
                     model.title.toLowerCase().includes(upApp.filterText.toLowerCase()) ||
                     model.transportHint.toLowerCase().includes(upApp.filterText.toLowerCase())
            height: visible ? 62 : 0
        }
    }
}
