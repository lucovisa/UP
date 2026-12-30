import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import "Translations.js" as T

ApplicationWindow {
    id: win
    width: 1280
    height: 800
    minimumWidth: 980
    minimumHeight: 640
    visible: true
    title: "UP"

    Settings {
        id: prefs
        category: "Appearance"
        property string theme: "auto"
        property string language: "auto"
        property string subscriptionUrl: ""
    }

    property bool dark: prefs.theme === "dark" || (prefs.theme === "auto" && systemPrefersDark)
    property string languageCode: T.resolveLanguage(prefs.language, systemLanguageName)
    property string selectedServerName: ""
    property int pageIndex: 0
    function tr(key) { return T.text(languageCode, key) }

    property color page: dark ? "#17191e" : "#f3f4f6"
    property color rail: dark ? "#111317" : "#ffffff"
    property color side: dark ? "#1c1f25" : "#ffffff"
    property color card: dark ? "#242830" : "#ffffff"
    property color cardAlt: dark ? "#2c3039" : "#f0f2f5"
    property color ink: dark ? "#f4f5f7" : "#20242b"
    property color muted: dark ? "#9da4b0" : "#747d8a"
    property color line: dark ? "#343943" : "#e2e5e9"
    property color accent: "#8271f5"
    color: page

    palette.window: page
    palette.windowText: ink
    palette.text: ink
    palette.buttonText: ink
    palette.base: card
    palette.button: cardAlt
    palette.highlight: accent
    palette.highlightedText: "#ffffff"
    palette.placeholderText: muted

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Compact navigation rail, like a dedicated desktop client.
        Rectangle {
            Layout.preferredWidth: 68
            Layout.fillHeight: true
            color: rail
            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: 16
                anchors.bottomMargin: 14
                spacing: 10
                Label { text: "U"; Layout.alignment: Qt.AlignHCenter; color: ink; font.pixelSize: 24; font.bold: true }
                Rectangle { Layout.fillWidth: true; height: 1; color: line; Layout.bottomMargin: 8 }
                Repeater {
                    model: [
                        { glyph: "→", hint: "Servers", page: 0 },
                        { glyph: "⌖", hint: "Routing", page: 1 },
                        { glyph: "▤", hint: "Logs", page: 2 },
                        { glyph: "⚙", hint: "Settings", page: 3 }
                    ]
                    delegate: Item {
                        Layout.fillWidth: true
                        height: 48
                        Rectangle {
                            anchors.fill: parent
                            anchors.leftMargin: 7
                            anchors.rightMargin: 7
                            radius: 11
                            color: win.pageIndex === modelData.page ? (dark ? "#302b4d" : "#eeeaff") : "transparent"
                        }
                        Label {
                            anchors.centerIn: parent
                            text: modelData.glyph
                            color: win.pageIndex === modelData.page ? accent : muted
                            font.pixelSize: 22
                        }
                        ToolTip.visible: navMouse.containsMouse
                        ToolTip.text: modelData.hint
                        MouseArea {
                            id: navMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.pageIndex = modelData.page
                        }
                    }
                }
                Item { Layout.fillHeight: true }
                Label { text: "ⓘ"; color: muted; font.pixelSize: 20; Layout.alignment: Qt.AlignHCenter }
            }
        }

        // Subscription and server list panel.
        Rectangle {
            Layout.preferredWidth: 405
            Layout.fillHeight: true
            color: side
            border.color: line
            border.width: 1
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 13
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: win.pageIndex === 3 ? win.tr("nav.settings") : win.tr("nav.servers"); color: ink; font.pixelSize: 25; font.bold: true }
                    Item { Layout.fillWidth: true }
                    Label { text: "↻"; color: muted; font.pixelSize: 21 }
                }
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        id: subscriptionField
                        Layout.fillWidth: true
                        text: prefs.subscriptionUrl
                        placeholderText: win.tr("servers.placeholder")
                        selectByMouse: true
                        onTextEdited: prefs.subscriptionUrl = text
                    }
                    Button {
                        text: "↓"
                        highlighted: true
                        onClicked: {
                            if (subscriptionField.text.trim().startsWith("https://") || subscriptionField.text.trim().startsWith("http://"))
                                upApp.fetchSubscription(subscriptionField.text.trim())
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        Layout.fillWidth: true
                        placeholderText: win.tr("servers.search")
                        text: upApp.filterText
                        onTextEdited: upApp.filterText = text
                    }
                    Button { text: "⋯"; onClicked: upApp.pingAll("1.1.1.1", 443) }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: line }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: prefs.subscriptionUrl.length > 0 ? "SUBSCRIPTION" : "SERVERS"; color: muted; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1.1 }
                    Item { Layout.fillWidth: true }
                    Label { text: serverList.count + ""; color: muted; font.pixelSize: 11 }
                }
                ListView {
                    id: serverList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    model: upApp.serversModel
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: visible ? 54 : 0
                        visible: upApp.filterText.length === 0 || model.title.toLowerCase().includes(upApp.filterText.toLowerCase()) || model.transportHint.toLowerCase().includes(upApp.filterText.toLowerCase())
                        radius: 8
                        color: serverList.currentIndex === index ? (dark ? "#343044" : "#efedff") : (serverMouse.containsMouse ? cardAlt : "transparent")
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 10
                            Rectangle { width: 29; height: 29; radius: 15; color: cardAlt
                                Label { anchors.centerIn: parent; text: "◉"; color: accent; font.pixelSize: 15 }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label { Layout.fillWidth: true; text: model.title; color: ink; font.pixelSize: 13; font.weight: Font.Medium; elide: Text.ElideRight }
                                Label { Layout.fillWidth: true; text: model.transportHint; color: muted; font.pixelSize: 10; elide: Text.ElideRight }
                            }
                            Label { text: model.latencyMs >= 0 ? model.latencyMs + " ms" : "›"; color: muted; font.pixelSize: 12 }
                        }
                        MouseArea {
                            id: serverMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                serverList.currentIndex = index
                                win.selectedServerName = model.title
                            }
                        }
                    }
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: line }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: upApp.connected ? "●" : "○"; color: upApp.connected ? "#39c98a" : muted }
                    Label { text: upApp.connected ? win.tr("status.connected") : win.tr("status.disconnected"); color: muted; font.pixelSize: 11 }
                    Item { Layout.fillWidth: true }
                    Label { text: "UP"; color: muted; font.pixelSize: 10; font.bold: true }
                }
            }
        }

        // Main workspace.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 58
                Layout.leftMargin: 26
                Layout.rightMargin: 26
                Label { text: [win.tr("nav.home"), "Routing", "Logs", win.tr("nav.settings")][win.pageIndex]; color: ink; font.pixelSize: 15; font.weight: Font.DemiBold }
                Item { Layout.fillWidth: true }
                ComboBox {
                    model: ["TUN - Sing-box", "TUN - Xray", "System Proxy"]
                    implicitWidth: 190
                    onActivated: upApp.runMode = currentIndex === 1 ? "Xray TUN" : currentIndex === 2 ? "Прокси" : "Sing-box"
                }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: line }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: win.pageIndex

                // Connection dashboard
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 30
                        spacing: 18
                        Item { Layout.fillHeight: true }
                        Label { text: upApp.connected ? win.tr("status.connected") : win.tr("status.disconnected"); color: muted; font.pixelSize: 12; Layout.alignment: Qt.AlignHCenter }
                        Rectangle {
                            Layout.preferredWidth: 230
                            Layout.preferredHeight: 230
                            Layout.alignment: Qt.AlignHCenter
                            radius: 115
                            color: dark ? "#20232c" : "#e8eaf0"
                            border.width: 1
                            border.color: dark ? "#3b4050" : "#d8dce5"
                            Rectangle {
                                anchors.centerIn: parent
                                width: 184; height: 184; radius: 92
                                color: dark ? "#191c24" : "#f5f6f9"
                                border.width: 5
                                border.color: upApp.connected ? "#39c98a" : accent
                                Label { anchors.centerIn: parent; text: "⏻"; color: upApp.connected ? "#39c98a" : accent; font.pixelSize: 76 }
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: win.selectedServerName.length ? win.selectedServerName : (serverList.count > 0 ? "Select a server" : "Add a subscription")
                            color: ink
                            font.pixelSize: 19
                            font.weight: Font.DemiBold
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }
                        Label { text: upApp.statusText; color: muted; font.pixelSize: 12; Layout.alignment: Qt.AlignHCenter }
                        Button {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 230
                            text: upApp.connected ? win.tr("dashboard.disconnect") : "Choose subscription"
                            highlighted: true
                            onClicked: {
                                if (upApp.connected) upApp.disconnectCore()
                                else win.pageIndex = 0
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // Routing
                ScrollView {
                    clip: true
                    ColumnLayout {
                        width: parent.width - 56
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 14
                        Label { text: "Routing"; color: ink; font.pixelSize: 22; font.bold: true }
                        Label { text: "Connection mode and DNS"; color: muted }
                        ComboBox { Layout.fillWidth: true; model: ["Sing-box TUN", "Xray TUN", "System Proxy"]; onActivated: upApp.runMode = currentIndex === 1 ? "Xray TUN" : currentIndex === 2 ? "Прокси" : "Sing-box" }
                        Switch { text: win.tr("settings.dns"); checked: upApp.localDns; onToggled: upApp.localDns = checked }
                    }
                }

                // Logs
                ScrollView {
                    clip: true
                    TextArea { width: parent.width; readOnly: true; wrapMode: TextEdit.Wrap; color: ink; text: upApp.logsText; background: null; padding: 22 }
                }

                // Settings
                ScrollView {
                    clip: true
                    ColumnLayout {
                        width: parent.width - 56
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 16
                        Label { text: win.tr("settings.appearance"); color: ink; font.pixelSize: 22; font.bold: true }
                        Rectangle {
                            Layout.fillWidth: true; implicitHeight: 180; radius: 12; color: card
                            ColumnLayout { anchors.fill: parent; anchors.margins: 18; spacing: 10
                                Label { text: win.tr("settings.themeHint"); color: muted; font.pixelSize: 12 }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: [{text: "System (fallback: Dark)", value: "auto"}, {text: win.tr("theme.dark"), value: "dark"}, {text: win.tr("theme.light"), value: "light"}]
                                    textRole: "text"
                                    currentIndex: prefs.theme === "dark" ? 1 : prefs.theme === "light" ? 2 : 0
                                    onActivated: prefs.theme = model[index].value
                                }
                                Label { text: win.tr("settings.language"); color: muted; font.pixelSize: 12 }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: T.languages
                                    textRole: "name"
                                    currentIndex: prefs.language === "auto" ? 0 : Math.max(1, ["en", "ru", "de", "fr", "es"].indexOf(win.languageCode) + 1)
                                    onActivated: prefs.language = model[index].code
                                }
                            }
                        }
                        Label { text: win.tr("settings.connection"); color: ink; font.pixelSize: 18; font.bold: true }
                        Rectangle {
                            Layout.fillWidth: true; implicitHeight: 110; radius: 12; color: card
                            ColumnLayout { anchors.fill: parent; anchors.margins: 18; spacing: 8
                                Label { text: win.tr("settings.mode"); color: muted }
                                ComboBox { Layout.fillWidth: true; model: ["Sing-box TUN", "Xray TUN", "System Proxy"]; onActivated: upApp.runMode = currentIndex === 1 ? "Xray TUN" : currentIndex === 2 ? "Прокси" : "Sing-box" }
                                Switch { text: win.tr("settings.dns"); checked: upApp.localDns; onToggled: upApp.localDns = checked }
                            }
                        }
                    }
                }
            }
        }
    }
}
