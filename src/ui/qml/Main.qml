import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore
import "Translations.js" as T

ApplicationWindow {
    id: win
    width: 1180
    height: 780
    minimumWidth: 860
    minimumHeight: 620
    visible: true
    title: "UP"

    Settings {
        id: prefs
        category: "Appearance"
        property string theme: "auto"
        property string language: "auto"
    }
    property bool dark: prefs.theme === "dark" || ((prefs.theme === "auto" || prefs.theme === "system") && systemPrefersDark)
    property string languageCode: T.resolveLanguage(prefs.language)
    function tr(key) { return T.text(languageCode, key) }
    property color page: dark ? "#0b1020" : "#f4f6fb"
    property color panel: dark ? "#121a2b" : "#ffffff"
    property color panel2: dark ? "#182338" : "#edf1f8"
    property color ink: dark ? "#f2f5fb" : "#172033"
    property color muted: dark ? "#9aa8bd" : "#68758b"
    property color accent: "#36c99a"
    property int pageIndex: 0
    property string configPath: ""

    color: page
    palette.window: page
    palette.windowText: ink
    palette.buttonText: ink
    palette.text: ink
    palette.base: panel
    palette.button: panel2
    palette.highlight: accent
    palette.highlightedText: "#07130f"
    palette.placeholderText: muted
    palette.toolTipBase: panel
    palette.toolTipText: ink

    FileDialog {
        id: configDialog
        title: "Выберите конфигурацию"
        nameFilters: ["Конфигурации (*.json *.yaml *.yml)", "Все файлы (*)"]
        onAccepted: {
            var url = selectedFile.toString()
            win.configPath = decodeURIComponent(url.replace(/^file:\/\//, ""))
            upApp.connectConfigFile(win.configPath)
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.preferredWidth: 238
            Layout.fillHeight: true
            color: panel
            border.color: dark ? "#243149" : "#e2e7f0"
            border.width: 1
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 22
                spacing: 18
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Image { source: "qrc:/up.png"; sourceSize.width: 42; sourceSize.height: 42; width: 42; height: 42 }
                    ColumnLayout { spacing: 0
                        Label { text: "UP"; font.pixelSize: 23; font.bold: true; color: ink }
                        Label { text: "PRIVATE CONNECTION"; font.pixelSize: 9; color: muted; font.letterSpacing: 1.4 }
                    }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: dark ? "#26334a" : "#e8edf5" }
                Repeater {
                    model: [{name:win.tr("nav.home"),symbol:"⌂"},{name:win.tr("nav.servers"),symbol:"◇"},{name:win.tr("nav.settings"),symbol:"⚙"}]
                    delegate: Item {
                        Layout.fillWidth: true; height: 48
                        Rectangle { anchors.fill: parent; radius: 12; color: win.pageIndex === index ? (dark ? "#1b3440" : "#e6f7f1") : "transparent" }
                        RowLayout { anchors.fill: parent; anchors.leftMargin: 14; spacing: 13
                            Label { text: modelData.symbol; font.pixelSize: 19; color: win.pageIndex === index ? accent : muted }
                            Label { text: modelData.name; font.pixelSize: 14; font.weight: win.pageIndex === index ? Font.DemiBold : Font.Normal; color: win.pageIndex === index ? ink : muted }
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: win.pageIndex = index }
                    }
                }
                Item { Layout.fillHeight: true }
                Rectangle { Layout.fillWidth: true; radius: 12; color: panel2; implicitHeight: 66
                    ColumnLayout { anchors.fill: parent; anchors.margins: 12; spacing: 3
                        Label { text: "Состояние"; color: muted; font.pixelSize: 11 }
                        Label { text: upApp.connected ? win.tr("status.connected") : win.tr("status.disconnected"); color: upApp.connected ? accent : ink; font.bold: true }
                    }
                }
                Label { text: "UP  •  Linux"; color: muted; font.pixelSize: 10 }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
            RowLayout {
                Layout.fillWidth: true; Layout.preferredHeight: 76
                Layout.leftMargin: 30; Layout.rightMargin: 30
                ColumnLayout { spacing: 2
                    Label { text: [win.tr("nav.home"), win.tr("nav.servers"), win.tr("nav.settings")][win.pageIndex]; color: ink; font.pixelSize: 23; font.bold: true }
                    Label { text: win.tr("header.subtitle"); color: muted; font.pixelSize: 12 }
                }
                Item { Layout.fillWidth: true }
                Button { text: win.tr("config.import"); onClicked: configDialog.open() }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: dark ? "#243149" : "#e2e7f0" }

            StackLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; currentIndex: win.pageIndex
                ScrollView {
                    id: homeScroll
                    clip: true
                    contentWidth: availableWidth
                    ColumnLayout {
                        width: Math.max(0, homeScroll.availableWidth - 48)
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 20
                        Rectangle {
                            Layout.fillWidth: true; Layout.minimumHeight: 250; Layout.preferredHeight: Math.max(250, heroContent.implicitHeight + 48); radius: 22; color: panel; border.color: dark ? "#263650" : "#e4e9f2"
                            RowLayout { id: heroContent; anchors.fill: parent; anchors.margins: 24; spacing: 20
                                ColumnLayout { Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 10
                                    Label { Layout.fillWidth: true; text: win.tr("dashboard.eyebrow"); color: muted; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1.5 }
                                    Label { Layout.fillWidth: true; text: upApp.connected ? win.tr("dashboard.connected") : win.tr("dashboard.ready"); color: ink; font.pixelSize: 25; font.bold: true; wrapMode: Text.Wrap; maximumLineCount: 2 }
                                    Label { Layout.fillWidth: true; text: upApp.statusText; color: muted; font.pixelSize: 13; wrapMode: Text.Wrap; maximumLineCount: 3; elide: Text.ElideRight }
                                    Button { text: upApp.connected ? win.tr("dashboard.disconnect") : win.tr("dashboard.connect"); highlighted: true; onClicked: { if (upApp.connected) upApp.disconnectCore(); else configDialog.open() } }
                                }
                                Rectangle { Layout.preferredWidth: 150; Layout.preferredHeight: 150; Layout.alignment: Qt.AlignVCenter; radius: 95; color: upApp.connected ? (dark ? "#123b35" : "#dff8ef") : panel2; border.width: 2; border.color: upApp.connected ? accent : (dark ? "#33425c" : "#d8dfeb")
                                    Label { anchors.centerIn: parent; text: "↑"; color: upApp.connected ? accent : muted; font.pixelSize: 76; font.bold: true }
                                }
                            }
                        }
                        GridLayout { Layout.fillWidth: true; columns: width < 620 ? 1 : 2; columnSpacing: 16; rowSpacing: 16
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 112; radius: 16; color: panel
                                ColumnLayout { anchors.fill: parent; anchors.margins: 18; spacing: 5
                                    Label { Layout.fillWidth: true; text: win.tr("dashboard.mode"); color: muted; font.pixelSize: 11; elide: Text.ElideRight }
                                    Label { Layout.fillWidth: true; text: upApp.runMode; color: ink; font.pixelSize: 19; font.bold: true; elide: Text.ElideRight }
                                }
                            }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 112; radius: 16; color: panel
                                ColumnLayout { anchors.fill: parent; anchors.margins: 18; spacing: 5
                                    Label { Layout.fillWidth: true; text: win.tr("dashboard.localDns"); color: muted; font.pixelSize: 11; elide: Text.ElideRight }
                                    Label { Layout.fillWidth: true; text: upApp.localDns ? win.tr("dns.enabled") : win.tr("dns.disabled"); color: ink; font.pixelSize: 19; font.bold: true; elide: Text.ElideRight }
                                }
                            }
                        }
                    }
                }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 28; spacing: 14
                    RowLayout { Layout.fillWidth: true
                        TextField { id: subUrl; Layout.fillWidth: true; placeholderText: win.tr("servers.placeholder") }
                        Button { text: win.tr("servers.import"); onClicked: { if (subUrl.text.startsWith("http://") || subUrl.text.startsWith("https://")) upApp.fetchSubscription(subUrl.text); else upApp.importSubscriptionPayload(subUrl.text) } }
                        Button { text: win.tr("servers.ping"); onClicked: upApp.pingAll("1.1.1.1", 443) }
                    }
                    TextField { Layout.fillWidth: true; placeholderText: win.tr("servers.search"); text: upApp.filterText; onTextEdited: upApp.filterText = text }
                    ListView { Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8; model: upApp.serversModel
                        delegate: Rectangle { width: ListView.view.width; height: visible ? 76 : 0; visible: upApp.filterText.length === 0 || model.title.toLowerCase().includes(upApp.filterText.toLowerCase()) || model.transportHint.toLowerCase().includes(upApp.filterText.toLowerCase()); radius: 13; color: panel; border.color: dark ? "#263650" : "#e4e9f2"
                            RowLayout { anchors.fill: parent; anchors.margins: 16
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Label {
                                        Layout.fillWidth: true
                                        text: model.title
                                        color: ink
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: model.transportHint
                                        color: muted
                                        font.pixelSize: 11
                                        elide: Text.ElideRight
                                    }
                                }
                                Label { text: model.latencyMs >= 0 ? model.latencyMs + " ms" : "—"; color: accent }
                            }
                        }
                    }
                }
                ScrollView {
                    id: settingsScroll
                    clip: true
                    contentWidth: availableWidth
                    ColumnLayout { width: Math.max(0, settingsScroll.availableWidth - 48); anchors.horizontalCenter: parent.horizontalCenter; spacing: 16
                        Rectangle { Layout.fillWidth: true; radius: 16; color: panel; border.color: dark ? "#263650" : "#e4e9f2"; implicitHeight: 250
                            ColumnLayout { anchors.fill: parent; anchors.margins: 20; spacing: 10
                                Label { text: win.tr("settings.appearance"); color: ink; font.pixelSize: 17; font.bold: true }
                                Label { text: win.tr("settings.themeHint"); color: muted; font.pixelSize: 12 }
                                ComboBox { Layout.fillWidth: true; model: [{text:win.tr("theme.auto"),value:"auto"},{text:win.tr("theme.dark"),value:"dark"},{text:win.tr("theme.light"),value:"light"}]; textRole: "text"; currentIndex: prefs.theme === "dark" ? 1 : prefs.theme === "light" ? 2 : 0; onActivated: prefs.theme = model[index].value }
                                Label { text: win.tr("settings.language"); color: muted; font.pixelSize: 12 }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: T.languages
                                    textRole: "name"
                                    currentIndex: prefs.language === "auto" ? 0 : win.languageCode === "en" ? 1 : win.languageCode === "ru" ? 2 : win.languageCode === "de" ? 3 : win.languageCode === "fr" ? 4 : 5
                                    onActivated: prefs.language = model[index].code
                                }
                            }
                        }
                        Rectangle { Layout.fillWidth: true; radius: 16; color: panel; border.color: dark ? "#263650" : "#e4e9f2"; implicitHeight: 210
                            ColumnLayout { anchors.fill: parent; anchors.margins: 20; spacing: 10
                                Label { text: win.tr("settings.connection"); color: ink; font.pixelSize: 17; font.bold: true }
                                Label { text: win.tr("settings.mode"); color: muted; font.pixelSize: 12 }
                                ComboBox { Layout.fillWidth: true; model: ["Sing-box", "Xray"]; currentIndex: upApp.runMode.toLowerCase().includes("xray") ? 1 : 0; onActivated: upApp.runMode = currentText }
                                Switch { text: win.tr("settings.dns"); checked: upApp.localDns; onToggled: upApp.localDns = checked }
                            }
                        }
                        Rectangle { Layout.fillWidth: true; radius: 16; color: panel; border.color: dark ? "#263650" : "#e4e9f2"; implicitHeight: 150
                            ColumnLayout { anchors.fill: parent; anchors.margins: 20; spacing: 6
                                Label { text: win.tr("settings.privacy"); color: ink; font.pixelSize: 17; font.bold: true }
                                Label { text: win.tr("settings.privacyText"); color: muted; wrapMode: Text.Wrap; Layout.fillWidth: true; font.pixelSize: 12 }
                            }
                        }
                    }
                }
            }
        }
    }
}
