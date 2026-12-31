import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore
import "Translations.js" as T

ApplicationWindow {
    id: win
    width: 1360
    height: 850
    minimumWidth: 1040
    minimumHeight: 680
    visible: true
    title: "UP"

    Settings {
        id: prefs
        category: "Appearance"
        property string theme: "auto"
        property string language: "auto"
        property string subscriptionUrl: ""
    }

    property bool dark: prefs.theme === "dark" || ((prefs.theme === "auto" || prefs.theme === "system") && systemPrefersDark)
    property string languageCode: T.resolveLanguage(prefs.language, systemLanguageName)
    property string selectedServerName: ""
    property int selectedServerIndex: -1
    property int pageIndex: 0
    property bool subscriptionBusy: false
    function tr(key) { return T.text(languageCode, key) }

    readonly property color backgroundColor: dark ? "#111318" : "#f4f5f8"
    readonly property color railColor: dark ? "#0d0f13" : "#ffffff"
    readonly property color sidebarColor: dark ? "#171a20" : "#ffffff"
    readonly property color panelColor: dark ? "#1c2028" : "#ffffff"
    readonly property color raisedColor: dark ? "#242a34" : "#f6f7fa"
    readonly property color raisedHover: dark ? "#2b323e" : "#eef0f5"
    readonly property color textColor: dark ? "#f3f5f8" : "#20242c"
    readonly property color secondaryText: dark ? "#a0a8b5" : "#737d8c"
    readonly property color borderColor: dark ? "#303641" : "#e4e7ed"
    readonly property color accent: "#8271f5"
    readonly property color accentSoft: dark ? "#302b4d" : "#f0edff"
    readonly property color green: "#36c98b"
    color: backgroundColor

    palette.window: backgroundColor
    palette.windowText: textColor
    palette.text: textColor
    palette.buttonText: textColor
    palette.base: raisedColor
    palette.button: raisedColor
    palette.highlight: accent
    palette.highlightedText: "#ffffff"
    palette.placeholderText: secondaryText

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Navigation rail
        Rectangle {
            Layout.preferredWidth: 72
            Layout.fillHeight: true
            color: railColor
            border.color: borderColor
            border.width: 0
            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: 17
                anchors.bottomMargin: 16
                spacing: 10
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    width: 40; height: 40; radius: 12
                    color: accent
                    Image { anchors.centerIn: parent; source: "qrc:/up.png"; sourceSize.width: 30; sourceSize.height: 30; width: 30; height: 30 }
                }
                Rectangle { Layout.fillWidth: true; Layout.leftMargin: 13; Layout.rightMargin: 13; height: 1; color: borderColor; Layout.topMargin: 7; Layout.bottomMargin: 7 }
                Repeater {
                    model: [
                        { icon: "connect", hint: "Connection", page: 0 },
                        { icon: "plus", hint: "Servers", page: 1 },
                        { icon: "globe", hint: "Routing", page: 2 },
                        { icon: "activity", hint: "Logs", page: 3 },
                        { icon: "settings", hint: "Settings", page: 4 }
                    ]
                    delegate: Item {
                        Layout.fillWidth: true
                        height: 48
                        Rectangle {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            radius: 12
                            color: win.pageIndex === modelData.page ? accentSoft : (navMouse.containsMouse ? raisedHover : "transparent")
                        }
                        Rectangle {
                            width: 3; height: 23; radius: 2
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            color: accent
                            visible: win.pageIndex === modelData.page
                        }
                        Image {
                            anchors.centerIn: parent
                            source: "qrc:/icons/" + modelData.icon + ".svg"
                            sourceSize.width: 22
                            sourceSize.height: 22
                            width: 22
                            height: 22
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
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    width: 34; height: 34; radius: 17
                    color: raisedColor
                    Label { anchors.centerIn: parent; text: "i"; color: secondaryText; font.pixelSize: 16; font.bold: true }
                }
            }
        }

        // Subscription and server sidebar
        Rectangle {
            Layout.preferredWidth: 390
            Layout.minimumWidth: 330
            Layout.maximumWidth: 440
            Layout.fillHeight: true
            color: sidebarColor
            border.color: borderColor
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 14

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: win.tr("nav.servers"); color: textColor; font.pixelSize: 23; font.weight: Font.DemiBold }
                    Item { Layout.fillWidth: true }
                    ToolButton {
                        icon.source: "qrc:/icons/refresh.svg"
                        icon.width: 20
                        icon.height: 20
                        palette.buttonText: secondaryText
                        onClicked: if (prefs.subscriptionUrl.trim().length > 0) upApp.fetchSubscription(prefs.subscriptionUrl.trim())
                        ToolTip.visible: hovered
                        ToolTip.text: win.tr("servers.refresh")
                    }
                    ToolButton {
                        text: "⋯"
                        font.pixelSize: 21
                        palette.buttonText: secondaryText
                        onClicked: upApp.pingAll("1.1.1.1", 443)
                        ToolTip.visible: hovered
                        ToolTip.text: win.tr("servers.ping")
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 92
                    radius: 13
                    color: raisedColor
                    border.color: borderColor
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 11
                        spacing: 7
                        RowLayout {
                            Layout.fillWidth: true
                            Image { source: "qrc:/icons/connect.svg"; sourceSize.width: 18; sourceSize.height: 18; width: 18; height: 18 }
                            Label { text: win.tr("servers.subscription"); color: textColor; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Item { Layout.fillWidth: true }
                            Label { text: serverList.count > 0 ? win.tr("servers.loaded") : win.tr("servers.notLoaded"); color: secondaryText; font.pixelSize: 10 }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            TextField {
                                id: subscriptionField
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                text: prefs.subscriptionUrl
                                placeholderText: win.tr("servers.placeholder")
                                selectByMouse: true
                                font.pixelSize: 12
                                background: Rectangle { radius: 8; color: dark ? "#171a20" : "#ffffff"; border.color: subscriptionField.activeFocus ? accent : borderColor }
                                onTextEdited: prefs.subscriptionUrl = text
                                onAccepted: fetchSubscriptionButton.clicked()
                            }
                            Button {
                                id: fetchSubscriptionButton
                                Layout.preferredWidth: 42
                                Layout.preferredHeight: 40
                                text: "↓"
                                font.pixelSize: 19
                                highlighted: true
                                onClicked: {
                                    const url = subscriptionField.text.trim()
                                    if (url.startsWith("https://") || url.startsWith("http://")) {
                                        prefs.subscriptionUrl = url
                                        upApp.fetchSubscription(url)
                                    }
                                }
                            }
                        }
                    }
                }

                TextField {
                    id: searchField
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    placeholderText: win.tr("servers.search")
                    text: upApp.filterText
                    leftPadding: 38
                    font.pixelSize: 12
                    background: Rectangle { radius: 9; color: raisedColor; border.color: searchField.activeFocus ? accent : borderColor }
                    Label { anchors.left: parent.left; anchors.leftMargin: 13; anchors.verticalCenter: parent.verticalCenter; text: "⌕"; color: secondaryText; font.pixelSize: 21 }
                    onTextEdited: upApp.filterText = text
                }

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: win.tr("servers.available"); color: secondaryText; font.pixelSize: 10; font.weight: Font.DemiBold; font.letterSpacing: 1.1 }
                    Item { Layout.fillWidth: true }
                    Label { text: serverList.count + ""; color: secondaryText; font.pixelSize: 11 }
                }

                ListView {
                    id: serverList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: upApp.serversModel
                    currentIndex: win.selectedServerIndex
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: visible ? 61 : 0
                        visible: upApp.filterText.length === 0 || model.title.toLowerCase().includes(upApp.filterText.toLowerCase()) || model.transportHint.toLowerCase().includes(upApp.filterText.toLowerCase())
                        radius: 10
                        color: serverMouse.containsMouse ? raisedHover : (win.selectedServerIndex === index ? accentSoft : "transparent")
                        border.width: win.selectedServerIndex === index ? 1 : 0
                        border.color: dark ? "#4a426f" : "#d9d2ff"
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 11
                            anchors.rightMargin: 10
                            spacing: 10
                            Rectangle {
                                width: 34; height: 34; radius: 17
                                color: dark ? "#333044" : "#e9e5ff"
                                Image { anchors.centerIn: parent; source: "qrc:/icons/server.svg"; sourceSize.width: 19; sourceSize.height: 19; width: 19; height: 19 }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Label { Layout.fillWidth: true; text: model.title; color: textColor; font.pixelSize: 13; font.weight: Font.Medium; elide: Text.ElideRight }
                                Label { Layout.fillWidth: true; text: model.transportHint; color: secondaryText; font.pixelSize: 10; elide: Text.ElideRight }
                            }
                            ColumnLayout {
                                spacing: 2
                                Label { text: model.latencyMs >= 0 ? model.latencyMs + " ms" : "—"; color: model.latencyMs >= 0 ? (model.latencyMs < 120 ? green : secondaryText) : secondaryText; font.pixelSize: 10; horizontalAlignment: Text.AlignRight }
                                Label { text: "›"; color: secondaryText; font.pixelSize: 17; Layout.alignment: Qt.AlignRight }
                            }
                        }
                        MouseArea {
                            id: serverMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                win.selectedServerIndex = index
                                win.selectedServerName = model.title
                            }
                        }
                    }
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: borderColor }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle { width: 8; height: 8; radius: 4; color: upApp.connected ? green : secondaryText }
                    Label { text: upApp.connected ? win.tr("status.connected") : win.tr("status.disconnected"); color: secondaryText; font.pixelSize: 11 }
                    Item { Layout.fillWidth: true }
                    Label { text: "UP"; color: secondaryText; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.2 }
                }
            }
        }

        // Main content area
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: backgroundColor
            ColumnLayout {
                anchors.fill: parent
                spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 68
                    Layout.leftMargin: 30
                    Layout.rightMargin: 28
                    ColumnLayout {
                        spacing: 2
                        Label {
                            text: [win.tr("nav.home"), win.tr("nav.servers"), win.tr("nav.routing"), win.tr("nav.logs"), win.tr("nav.settings")][win.pageIndex]
                            color: textColor; font.pixelSize: 19; font.weight: Font.DemiBold
                        }
                        Label { text: win.tr("header.subtitle"); color: secondaryText; font.pixelSize: 11 }
                    }
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        Layout.preferredWidth: 170; Layout.preferredHeight: 36; radius: 9
                        color: raisedColor; border.color: borderColor
                        ComboBox {
                            anchors.fill: parent
                            anchors.leftMargin: 7; anchors.rightMargin: 5
                            model: ["TUN · Sing-box", "TUN · Xray", "System Proxy"]
                            currentIndex: upApp.runMode.toLowerCase().includes("xray") ? 1 : upApp.runMode === "Прокси" ? 2 : 0
                            font.pixelSize: 11
                            onActivated: upApp.runMode = currentIndex === 1 ? "Xray TUN" : currentIndex === 2 ? "Прокси" : "Sing-box"
                        }
                    }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: borderColor }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.pageIndex

                    // Connection dashboard: compact status ring and selected-server footer.
                    Item {
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 34
                            anchors.rightMargin: 34
                            anchors.topMargin: 22
                            anchors.bottomMargin: 24
                            spacing: 0
                            Item { Layout.fillHeight: true; Layout.minimumHeight: 12 }
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: upApp.connected ? win.tr("dashboard.connected") : win.tr("dashboard.ready")
                                color: secondaryText
                                font.pixelSize: 12
                                font.letterSpacing: 1.0
                            }
                            Item { Layout.preferredHeight: 20 }
                            Item {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: 270
                                Layout.preferredHeight: 270
                                Rectangle {
                                    anchors.fill: parent
                                    radius: 135
                                    color: "transparent"
                                    border.width: 1
                                    border.color: dark ? "#282e3a" : "#e4e7ef"
                                }
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 226; height: 226; radius: 113
                                    color: dark ? "#191e28" : "#e9ecf3"
                                    border.width: 1
                                    border.color: dark ? "#30394a" : "#d9deea"
                                }
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 184; height: 184; radius: 92
                                    color: dark ? "#202633" : "#ffffff"
                                    border.width: 6
                                    border.color: upApp.connected ? green : accent
                                }
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 148; height: 148; radius: 74
                                    color: dark ? "#171c25" : "#f7f8fb"
                                    border.width: 1
                                    border.color: borderColor
                                    ColumnLayout {
                                        anchors.centerIn: parent
                                        spacing: 5
                                        Label {
                                            text: "⏻"
                                            color: upApp.connected ? green : accent
                                            font.pixelSize: 58
                                            Layout.alignment: Qt.AlignHCenter
                                        }
                                        Label {
                                            text: upApp.connected ? win.tr("status.connected") : win.tr("status.disconnected")
                                            color: secondaryText
                                            font.pixelSize: 10
                                            font.letterSpacing: 0.8
                                            Layout.alignment: Qt.AlignHCenter
                                        }
                                    }
                                }
                            }
                            Item { Layout.preferredHeight: 20 }
                            Label {
                                Layout.fillWidth: true
                                text: win.selectedServerName.length ? win.selectedServerName : win.tr("dashboard.noServer")
                                color: textColor
                                font.pixelSize: 19
                                font.weight: Font.DemiBold
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: win.selectedServerIndex >= 0 ? win.tr("dashboard.selectedServer") : win.tr("dashboard.pickServerHint")
                                color: secondaryText
                                font.pixelSize: 11
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                            }
                            Item { Layout.preferredHeight: 16 }
                            Rectangle {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: Math.min(390, parent.width)
                                Layout.preferredHeight: 72
                                radius: 13
                                color: panelColor
                                border.color: borderColor
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 15
                                    anchors.rightMargin: 15
                                    spacing: 12
                                    Rectangle {
                                        width: 38; height: 38; radius: 19
                                        color: accentSoft
                                        Image { anchors.centerIn: parent; source: "qrc:/icons/server.svg"; sourceSize.width: 20; sourceSize.height: 20; width: 20; height: 20 }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 3
                                        Label { text: win.tr("dashboard.activeServer"); color: secondaryText; font.pixelSize: 10 }
                                        Label {
                                            Layout.fillWidth: true
                                            text: win.selectedServerName.length ? win.selectedServerName : win.tr("dashboard.notSelected")
                                            color: textColor; font.pixelSize: 12; font.weight: Font.Medium
                                            elide: Text.ElideRight
                                        }
                                    }
                                    Label {
                                        text: win.selectedServerIndex >= 0 ? "✓" : "—"
                                        color: win.selectedServerIndex >= 0 ? green : secondaryText
                                        font.pixelSize: 17
                                    }
                                }
                            }
                            Item { Layout.preferredHeight: 14 }
                            RowLayout {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: Math.min(390, parent.width)
                                Button {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 43
                                    text: upApp.connected ? win.tr("dashboard.disconnect") : win.tr("servers.ping")
                                    highlighted: true
                                    onClicked: {
                                        if (upApp.connected) upApp.disconnectCore()
                                        else if (win.selectedServerIndex >= 0) upApp.pingAll("1.1.1.1", 443)
                                        else win.pageIndex = 1
                                    }
                                }
                                Button {
                                    Layout.preferredWidth: 48
                                    Layout.preferredHeight: 43
                                    text: "›"
                                    font.pixelSize: 23
                                    onClicked: win.pageIndex = 1
                                    ToolTip.visible: hovered
                                    ToolTip.text: win.tr("nav.servers")
                                }
                            }
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.topMargin: 9
                                Layout.fillWidth: true
                                text: upApp.statusText
                                color: secondaryText
                                font.pixelSize: 10
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                            }
                            Item { Layout.fillHeight: true; Layout.minimumHeight: 12 }
                        }
                    }

                    // Server overview page
                    Item {
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 28
                            spacing: 16
                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: win.tr("servers.overview"); color: textColor; font.pixelSize: 20; font.weight: Font.DemiBold }
                                Item { Layout.fillWidth: true }
                                Button { text: win.tr("servers.ping"); onClicked: upApp.pingAll("1.1.1.1", 443) }
                            }
                            Label { text: win.tr("servers.overviewHint"); color: secondaryText; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }
                            ListView {
                                Layout.fillWidth: true; Layout.fillHeight: true
                                clip: true; spacing: 7; model: upApp.serversModel
                                delegate: Rectangle {
                                    width: ListView.view.width; height: 66; radius: 11
                                    color: serverOverviewMouse.containsMouse ? raisedHover : panelColor
                                    border.color: win.selectedServerIndex === index ? accent : borderColor
                                    RowLayout {
                                        anchors.fill: parent; anchors.margins: 13; spacing: 12
                                        Rectangle { width: 36; height: 36; radius: 18; color: accentSoft; Image { anchors.centerIn: parent; source: "qrc:/icons/server.svg"; sourceSize.width: 20; sourceSize.height: 20; width: 20; height: 20 } }
                                        ColumnLayout { Layout.fillWidth: true; spacing: 3
                                            Label { Layout.fillWidth: true; text: model.title; color: textColor; font.pixelSize: 13; font.weight: Font.Medium; elide: Text.ElideRight }
                                            Label { Layout.fillWidth: true; text: model.transportHint; color: secondaryText; font.pixelSize: 10; elide: Text.ElideRight }
                                        }
                                        Label { text: model.latencyMs >= 0 ? model.latencyMs + " ms" : "—"; color: secondaryText; font.pixelSize: 11 }
                                        Label { text: "›"; color: secondaryText; font.pixelSize: 20 }
                                    }
                                    MouseArea { id: serverOverviewMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: { win.selectedServerIndex = index; win.selectedServerName = model.title; win.pageIndex = 0 } }
                                }
                            }
                        }
                    }

                    // Routing page
                    Item {
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 30; spacing: 12
                            Label { text: win.tr("nav.routing"); color: textColor; font.pixelSize: 21; font.weight: Font.DemiBold }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 90; radius: 12; color: panelColor; border.color: borderColor
                                ColumnLayout { anchors.fill: parent; anchors.margins: 16; spacing: 5
                                    Label { text: win.tr("settings.mode"); color: secondaryText; font.pixelSize: 11 }
                                    Label { text: upApp.runMode; color: textColor; font.pixelSize: 16; font.weight: Font.Medium }
                                }
                            }
                            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 90; radius: 12; color: panelColor; border.color: borderColor
                                RowLayout { anchors.fill: parent; anchors.margins: 16
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 4
                                        Label {
                                            text: win.tr("settings.dns")
                                            color: textColor
                                            font.pixelSize: 14
                                        }
                                        Label {
                                            text: upApp.localDns ? win.tr("dns.enabled") : win.tr("dns.disabled")
                                            color: secondaryText
                                            font.pixelSize: 11
                                        }
                                    }
                                    Switch { checked: upApp.localDns; onToggled: upApp.localDns = checked }
                                }
                            }
                            Item { Layout.fillHeight: true }
                        }
                    }

                    // Logs page
                    Item {
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 28; spacing: 12
                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: win.tr("nav.logs")
                                    color: textColor
                                    font.pixelSize: 20
                                    font.weight: Font.DemiBold
                                }
                                Item { Layout.fillWidth: true }
                                Button {
                                    text: win.tr("logs.copy")
                                    onClicked: logArea.selectAll()
                                }
                            }
                            ScrollView { Layout.fillWidth: true; Layout.fillHeight: true
                                TextArea { id: logArea; width: parent.width; readOnly: true; selectByMouse: true; text: upApp.logsText; color: textColor; font.family: "monospace"; font.pixelSize: 11; wrapMode: TextEdit.Wrap; background: Rectangle { radius: 10; color: panelColor; border.color: borderColor } }
                            }
                        }
                    }

                    // Settings page
                    Item {
                        ScrollView {
                            anchors.fill: parent; clip: true
                            ColumnLayout {
                                width: Math.max(0, parent.width - 56); anchors.horizontalCenter: parent.horizontalCenter
                                spacing: 14
                                Label { text: win.tr("nav.settings"); color: textColor; font.pixelSize: 21; font.weight: Font.DemiBold }
                                Rectangle { Layout.fillWidth: true; implicitHeight: 160; radius: 12; color: panelColor; border.color: borderColor
                                    ColumnLayout { anchors.fill: parent; anchors.margins: 16; spacing: 9
                                        Label { text: win.tr("settings.appearance"); color: textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
                                        Label { text: win.tr("settings.themeHint"); color: secondaryText; font.pixelSize: 11 }
                                        ComboBox { Layout.fillWidth: true; model: [{text:win.tr("theme.auto"),value:"auto"},{text:win.tr("theme.dark"),value:"dark"},{text:win.tr("theme.light"),value:"light"}]; textRole: "text"; currentIndex: prefs.theme === "dark" ? 1 : prefs.theme === "light" ? 2 : 0; onActivated: prefs.theme = model[index].value }
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; implicitHeight: 150; radius: 12; color: panelColor; border.color: borderColor
                                    ColumnLayout { anchors.fill: parent; anchors.margins: 16; spacing: 9
                                        Label { text: win.tr("settings.language"); color: textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
                                        ComboBox { Layout.fillWidth: true; model: T.languages; textRole: "name"; currentIndex: prefs.language === "auto" ? 0 : win.languageCode === "en" ? 1 : win.languageCode === "ru" ? 2 : win.languageCode === "de" ? 3 : win.languageCode === "fr" ? 4 : 5; onActivated: prefs.language = model[index].code }
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; implicitHeight: 120; radius: 12; color: panelColor; border.color: borderColor
                                    ColumnLayout { anchors.fill: parent; anchors.margins: 16; spacing: 8
                                        Label { text: win.tr("settings.connection"); color: textColor; font.pixelSize: 14; font.weight: Font.DemiBold }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Label {
                                                Layout.fillWidth: true
                                                text: win.tr("settings.dns")
                                                color: textColor
                                                font.pixelSize: 12
                                            }
                                            Switch {
                                                checked: upApp.localDns
                                                onToggled: upApp.localDns = checked
                                            }
                                        }
                                    }
                                }
                                Label { Layout.fillWidth: true; text: win.tr("settings.privacyText"); color: secondaryText; font.pixelSize: 10; wrapMode: Text.Wrap }
                                Item { Layout.preferredHeight: 18 }
                            }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: connectionNotice
        modal: true
        anchors.centerIn: parent
        width: Math.min(430, win.width - 40)
        title: win.tr("connection.unavailableTitle")
        standardButtons: Dialog.Ok
        Label { width: parent.width; text: win.tr("connection.unavailableText"); color: textColor; wrapMode: Text.Wrap }
    }
}
