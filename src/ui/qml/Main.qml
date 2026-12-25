import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

ApplicationWindow {
    id: root
    width: 420
    height: 700
    minimumWidth: 360
    minimumHeight: 560
    visible: true
    title: "UP"
    color: "#0b0e14"

    property int currentTab: 0
    property string configPath: ""
    property string selectedServerName: "Автовыбор"
    property string selectedServerPing: "-- ms"

    Settings {
        id: appSettings
        category: "Core"
        property alias configPath: root.configPath
    }

    FileDialog {
        id: configFileDialog
        title: "Выберите файл конфигурации"
        nameFilters: ["Конфигурация (*.json *.yaml *.yml)", "Все файлы (*)"]
        onAccepted: {
            var raw = selectedFile.toString()
            root.configPath = raw.startsWith("file://")
                ? decodeURIComponent(raw.replace(/^file:\/\//, ""))
                : raw
            upApp.connectConfigFile(root.configPath)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Верхняя минималистичная шапка
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            spacing: 12

            Text {
                text: "UP"
                color: "#f8fafc"
                font.pixelSize: 20
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            Button {
                flat: true
                text: "Конфиг"
                palette.buttonText: "#94a3b8"
                onClicked: configFileDialog.open()
            }
        }

        // Основная область вкладок
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentTab

            // 0: Главная (стиль Happ)
            Item {
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 28
                    width: Math.min(parent.width - 48, 340)

                    // Статус
                    ColumnLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 6

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: upApp.connected ? "Подключено" : "Отключено"
                            color: upApp.connected ? "#22c55e" : "#e2e8f0"
                            font.pixelSize: 22
                            font.bold: true
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: upApp.statusText
                            color: "#64748b"
                            font.pixelSize: 13
                        }
                    }

                    // Большая круглая кнопка подключения
                    Item {
                        Layout.alignment: Qt.AlignHCenter
                        width: 168
                        height: 168

                        // Внешнее кольцо
                        Rectangle {
                            anchors.fill: parent
                            radius: width / 2
                            color: "transparent"
                            border.width: 3
                            border.color: upApp.connected ? "#22c55e" : "#1e293b"
                        }

                        // Сама кнопка
                        Rectangle {
                            id: powerCircle
                            anchors.centerIn: parent
                            width: 140
                            height: 140
                            radius: width / 2
                            color: upApp.connected ? "#14532d" : "#161b26"
                            border.width: 1
                            border.color: upApp.connected ? "#22c55e" : "#2d3748"

                            Text {
                                anchors.centerIn: parent
                                text: "⏻"
                                font.pixelSize: 52
                                color: upApp.connected ? "#4ade80" : "#e2e8f0"
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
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

                    // Карточка выбранного сервера
                    Rectangle {
                        Layout.fillWidth: true
                        height: 64
                        radius: 14
                        color: "#131823"
                        border.width: 1
                        border.color: "#1f2937"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 12

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    text: root.selectedServerName
                                    color: "#f1f5f9"
                                    font.pixelSize: 15
                                    font.bold: true
                                }

                                Text {
                                    text: "Нажмите, чтобы выбрать сервер"
                                    color: "#64748b"
                                    font.pixelSize: 12
                                }
                            }

                            Text {
                                text: root.selectedServerPing
                                color: "#38bdf8"
                                font.pixelSize: 13
                            }

                            Text {
                                text: "›"
                                color: "#64748b"
                                font.pixelSize: 22
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.currentTab = 1
                        }
                    }
                }
            }

            // 1: Список серверов и подписок
            ServersPage {}

            // 2: Настройки (роутинг, ядра, логи)
            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                TabBar {
                    id: settingsTabs
                    Layout.fillWidth: true
                    background: Rectangle { color: "#11161f" }

                    TabButton { text: "Маршруты" }
                    TabButton { text: "Логи" }
                    TabButton { text: "Ядра" }
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: settingsTabs.currentIndex

                    RoutingPage {}
                    LogsPage {}
                    SettingsPage {}
                }
            }
        }

        // Нижняя навигация (3 вкладки)
        Rectangle {
            Layout.fillWidth: true
            height: 60
            color: "#0f131b"
            border.width: 1
            border.color: "#1a2230"

            RowLayout {
                anchors.fill: parent
                spacing: 0

                Repeater {
                    model: [
                        { label: "Главная", idx: 0 },
                        { label: "Серверы", idx: 1 },
                        { label: "Настройки", idx: 2 }
                    ]

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 2

                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: modelData.label
                                font.pixelSize: 13
                                font.bold: root.currentTab === modelData.idx
                                color: root.currentTab === modelData.idx ? "#38bdf8" : "#64748b"
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.currentTab = modelData.idx
                        }
                    }
                }
            }
        }
    }
}