import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore
import "Translations.js" as T

ApplicationWindow {
    id: win
    width: 400; height: 820; minimumWidth: 320; minimumHeight: 560
    visible: true; title: "UP"
    Settings { id: prefs; category: "Appearance"; property string theme: "auto"; property string language: "auto" }
    property bool dark: prefs.theme === "dark" || ((prefs.theme === "auto" || prefs.theme === "system") && systemPrefersDark)
    property string languageCode: T.resolveLanguage(prefs.language)
    function tr(key) { return T.text(languageCode, key) }
    property color page: dark ? "#0b1020" : "#f4f6fb"
    property color panel: dark ? "#121a2b" : "#ffffff"
    property color ink: dark ? "#f2f5fb" : "#172033"
    property color muted: dark ? "#9aa8bd" : "#68758b"
    property color accent: "#36c99a"
    property int tab: 0
    color: page; palette.window: page; palette.windowText: ink; palette.text: ink; palette.buttonText: ink; palette.base: panel; palette.button: panel; palette.highlight: accent; palette.highlightedText: "#07130f"; palette.placeholderText: muted; palette.toolTipBase: panel; palette.toolTipText: ink
    FileDialog { id: configDialog; title: "Выберите конфигурацию"; nameFilters: ["Конфигурации (*.json *.yaml *.yml)", "Все файлы (*)"]; onAccepted: upApp.connectConfigFile(decodeURIComponent(selectedFile.toString().replace(/^file:\/\//,""))) }
    ColumnLayout { anchors.fill: parent; spacing: 0
        RowLayout { Layout.fillWidth: true; Layout.preferredHeight: 68; Layout.leftMargin: 20; Layout.rightMargin: 20
            Image { source: "qrc:/up.png"; sourceSize.width: 36; sourceSize.height: 36; width: 36; height: 36 }
            Label { text: "UP"; color: ink; font.pixelSize: 23; font.bold: true }
            Item { Layout.fillWidth: true }
            Label { text: upApp.connected ? "●" : "○"; color: upApp.connected ? accent : muted; font.pixelSize: 20 }
        }
        StackLayout { Layout.fillWidth: true; Layout.fillHeight: true; currentIndex: win.tab
            ColumnLayout { Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 20; spacing: 18
                Item { Layout.fillHeight: true }
                Label { Layout.alignment: Qt.AlignHCenter; text: upApp.connected ? win.tr("status.connected") : win.tr("status.disconnected"); color: ink; font.pixelSize: 25; font.bold: true }
                Label { Layout.alignment: Qt.AlignHCenter; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: upApp.statusText; color: muted; font.pixelSize: 12 }
                Rectangle { Layout.alignment: Qt.AlignHCenter; width: 176; height: 176; radius: 88; color: panel; border.width: 3; border.color: upApp.connected ? accent : (dark ? "#34425a" : "#dce3ee")
                    Label { anchors.centerIn: parent; text: "↑"; color: upApp.connected ? accent : muted; font.pixelSize: 76 }
                    MouseArea { anchors.fill: parent; onClicked: upApp.connected ? upApp.disconnectCore() : configDialog.open() }
                }
                Button { Layout.fillWidth: true; text: upApp.connected ? win.tr("dashboard.disconnect") : win.tr("dashboard.connect"); highlighted: true; onClicked: upApp.connected ? upApp.disconnectCore() : configDialog.open() }
                Item { Layout.fillHeight: true }
            }
            ColumnLayout { Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 16; spacing: 12
                TextField { id: sub; Layout.fillWidth: true; placeholderText: win.tr("servers.placeholder") }
                RowLayout { Layout.fillWidth: true
                    Button { Layout.fillWidth: true; text: win.tr("servers.import"); onClicked: { if (sub.text.startsWith("http")) upApp.fetchSubscription(sub.text); else upApp.importSubscriptionPayload(sub.text) } }
                    Button { text: win.tr("servers.ping"); onClicked: upApp.pingAll("1.1.1.1",443) }
                }
                ListView { Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8; model: upApp.serversModel
                    delegate: Rectangle { width: ListView.view.width; height: 68; radius: 12; color: panel
                        RowLayout { anchors.fill: parent; anchors.margins: 12
                            ColumnLayout {
                                Layout.fillWidth: true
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
                            Label { text: model.latencyMs >= 0 ? model.latencyMs+" ms" : "—"; color: accent }
                        }
                    }
                }
            }
            ScrollView { id: settingsScroll; clip: true; contentWidth: availableWidth; ColumnLayout { width: Math.max(0, settingsScroll.availableWidth - 24); anchors.horizontalCenter: parent.horizontalCenter; spacing: 14
                Label { text: win.tr("nav.settings"); color: ink; font.pixelSize: 22; font.bold: true }
                Label { text: win.tr("settings.appearance"); color: muted }
                ComboBox { Layout.fillWidth: true; model: [{text:win.tr("theme.auto"),value:"auto"},{text:win.tr("theme.dark"),value:"dark"},{text:win.tr("theme.light"),value:"light"}]; textRole:"text"; currentIndex: prefs.theme === "dark" ? 1 : prefs.theme === "light" ? 2 : 0; onActivated: prefs.theme = model[index].value }
                Label { text: win.tr("settings.language"); color: muted }
                ComboBox { Layout.fillWidth: true; model: T.languages; textRole: "name"; currentIndex: prefs.language === "auto" ? 0 : win.languageCode === "en" ? 1 : win.languageCode === "ru" ? 2 : win.languageCode === "de" ? 3 : win.languageCode === "fr" ? 4 : 5; onActivated: prefs.language = model[index].code }
                Label { text: win.tr("settings.mode"); color: muted }
                ComboBox { Layout.fillWidth: true; model: ["Sing-box","Xray"]; currentIndex: upApp.runMode.toLowerCase().includes("xray") ? 1 : 0; onActivated: upApp.runMode = currentText }
                Switch { text: win.tr("settings.dns"); checked: upApp.localDns; onToggled: upApp.localDns = checked }
                Label { text: win.tr("settings.privacyText"); color: muted; wrapMode: Text.Wrap; Layout.fillWidth: true }
            } }
        }
        Rectangle { Layout.fillWidth: true; height: 68; color: panel
            RowLayout { anchors.fill: parent; anchors.margins: 6
                Repeater { model: [{name:win.tr("nav.home"),icon:"⌂"},{name:win.tr("nav.servers"),icon:"◇"},{name:win.tr("nav.settings"),icon:"⚙"}]
                    delegate: Item { Layout.fillWidth: true; Layout.fillHeight: true
                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 2
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: modelData.icon
                                color: win.tab === index ? accent : muted
                                font.pixelSize: 19
                            }
                            Label {
                                text: modelData.name
                                color: win.tab === index ? ink : muted
                                font.pixelSize: 10
                            }
                        }
                        MouseArea { anchors.fill: parent; onClicked: win.tab=index }
                    }
                }
            }
        }
    }
}
