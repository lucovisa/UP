import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

ApplicationWindow {
    id: root
    width: 980
    height: 640
    visible: true
    title: "UP"
    color: "#0e1116"

    property int currentTab: 0
    property string configPath: ""

    // Сохранение выбранного пути к конфигу между запусками
    Settings {
        id: appSettings
        category: "Core"
        property alias configPath: root.configPath
    }

    // Диалог выбора файла конфигурации при первом запуске
    FileDialog {
        id: configFileDialog
        title: "Выберите файл конфигурации"
        nameFilters: ["Файлы конфигурации (*.json *.yaml *.yml)", "Все файлы (*)"]
        onAccepted: {
            var raw = selectedFile.toString()
            var localPath = raw.startsWith("file://")
                ? decodeURIComponent(raw.replace(/^file:\/\//, ""))
                : raw
            root.configPath = localPath
            upApp.connectConfigFile(root.configPath)
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        NavRail {
            Layout.fillHeight: true
            Layout.preferredWidth: 72
            currentIndex: root.currentTab
            onSelectIndex: function(idx) { root.currentTab = idx }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                height: 64
                color: "#141922"

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    Text {
                        text: upApp.statusText
                        color: upApp.connected ? "#22c55e" : "#94a3b8"
                        font.pixelSize: 15
                        font.bold: true
                    }

                    ModeSelector {
                        currentMode: upApp.runMode
                        onModeSelected: function(mode) { upApp.runMode = mode }
                    }

                    Switch {
                        text: "Локальный DNS"
                        checked: upApp.localDns
                        onToggled: upApp.localDns = checked
                    }

                    Item { Layout.fillWidth: true }

                    // Кнопка выбора или смены файла конфигурации
                    Button {
                        text: root.configPath.length > 0 ? "Конфиг" : "Выбрать конфиг"
                        ToolTip.visible: hovered
                        ToolTip.text: root.configPath.length > 0 ? root.configPath : "Файл конфигурации не выбран"
                        onClicked: configFileDialog.open()
                    }

                    Button {
                        text: upApp.connected ? "Отключить" : "Подключить"
                        onClicked: {
                            if (upApp.connected) {
                                upApp.disconnectCore()
                            } else if (root.configPath.length > 0) {
                                upApp.connectConfigFile(root.configPath)
                            } else {
                                configFileDialog.open()
                            }
                        }
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: root.currentTab

                ServersPage {}
                RoutingPage {}
                LogsPage {}
                SettingsPage {}
            }
        }
    }
}
