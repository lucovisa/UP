import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:pane
    required property var app
    color:app.side
    property alias count:list.count
    function clear(){search.clear();address.clear();remember.checked=false}
    function focusLink(){address.forceActiveFocus()}
    function focusSearch(){search.forceActiveFocus()}
    ColumnLayout {
        anchors.fill:parent
        anchors.margins:pane.app.gutter
        spacing:14
        RowLayout {
            Layout.fillWidth:true
            Word {Layout.fillWidth:true;text:pane.app.t("servers");font.pixelSize:23;font.weight:Font.DemiBold}
            UpButton {
                app:pane.app
                visible:!!app.activeUrl
                text:app.t("refresh")
                enabled:!app.locked
                quiet:true
                onClicked:app.refresh()
            }
            UpButton {
                app:pane.app
                Layout.preferredWidth:44
                visible:app.compact||!!app.activeUrl||app.hasNodes
                text:"+"
                font.pixelSize:24
                Accessible.name:app.t("add")
                enabled:!app.locked
                ToolTip.visible:hovered
                ToolTip.text:app.t("add")
                onClicked:app.openLink()
            }
        }
        TextField {
            id:search
            visible:pane.app.hasNodes
            Layout.fillWidth:true
            Layout.minimumWidth:0
            implicitHeight:42
            leftPadding:13
            rightPadding:44
            selectByMouse:true
            placeholderText:pane.app.t("search")
            color:pane.app.ink
            placeholderTextColor:pane.app.sub
            onTextChanged:pane.app.api.search(text)
            background:Rectangle {radius:4;color:pane.app.bg;border.color:search.activeFocus?pane.app.accent:pane.app.edge}
            UpButton {
                app:pane.app
                visible:search.text.length>0
                anchors.right:parent.right
                width:42
                quiet:true
                text:"×"
                onClicked:search.clear()
            }
        }
        RowLayout {
            visible:!!pane.app.activeUrl && pane.app.hasNodes
            Word {Layout.fillWidth:true;text:pane.app.opts.hideHost?pane.app.t("subscription"):pane.app.activeUrl.split("/")[2]||"";color:pane.app.sub}
            Word {text:list.count;font.family:"monospace";color:pane.app.sub}
        }
        Rectangle { Layout.fillWidth:true;implicitHeight:1;color:pane.app.edge }
        ListView {
            id:list
            visible:list.count>0
            Layout.fillWidth:true
            Layout.fillHeight:true
            Layout.minimumHeight:0
            clip:true
            model:pane.app.api.serversModel
            ScrollBar.vertical:ScrollBar {}
            delegate: AbstractButton {
                id:row
                required property string serverId
                required property string title
                required property string transportHint
                required property int latencyMs
                readonly property bool chosen:pane.app.selected===Number(serverId)-1
                width:list.width
                height:pane.app.opts.dense?48:68
                enabled:!pane.app.locked
                Accessible.name:title
                onClicked:pane.app.choose(Number(serverId)-1,title,transportHint,latencyMs)
                background:Rectangle {
                    color:row.chosen?pane.app.tint:"transparent"
                    border.color:row.visualFocus?pane.app.accent:"transparent"
                    radius:4
                }
                contentItem:RowLayout {
                    spacing:12
                    Word {
                        Layout.leftMargin:12
                        font.family:"monospace"
                        font.pixelSize:12
                        text:row.serverId.padStart(2,"0")
                        color:row.chosen?pane.app.accent:pane.app.sub
                    }
                    ColumnLayout {
                        Layout.fillWidth:true
                        Layout.minimumWidth:0
                        spacing:3
                        Word { Layout.fillWidth:true;text:row.title;font.weight:Font.DemiBold;color:pane.app.ink }
                        Word { Layout.fillWidth:true;visible:pane.app.opts.showProtocol && !pane.app.opts.dense;text:row.transportHint;font.pixelSize:11;font.letterSpacing:1;color:pane.app.sub }
                    }
                    Word {visible:pane.app.opts.showLatency && row.latencyMs!==-1;text:pane.app.ms(row.latencyMs);color:pane.app.sub;font.pixelSize:12}
                    Rectangle {
                        Layout.rightMargin:13
                        implicitHeight:16
                        implicitWidth:16
                        radius:8
                        color:"transparent"
                        border.color:row.chosen?pane.app.accent:pane.app.sub
                        Rectangle {anchors.centerIn:parent;width:8;height:8;radius:4;color:pane.app.accent;visible:row.chosen}
                    }
                }
            }
        }
        ColumnLayout {
                Layout.fillWidth:true
                Layout.fillHeight:true
                spacing:16
                visible:!list.count
                Word {
                    Layout.fillWidth:true
                    visible:!search.text && !pane.app.api.busy
                    text:pane.app.t(pane.app.activeUrl?"subscription":"add")
                    font.pixelSize:18
                    font.weight:Font.Bold
                    color:pane.app.ink
                }
                Word {
                    Layout.fillWidth:true
                    text:pane.app.t(search.text?"nothing":pane.app.api.busy?"loading":pane.app.activeUrl?"loadSaved":"hint")
                    color:pane.app.sub
                    wrapMode:Text.Wrap
                }
                TextField {
                    id:address
                    visible:!pane.app.hasNodes && !pane.app.activeUrl
                    Layout.fillWidth:true
                    Layout.minimumWidth:0
                    implicitHeight:46
                    placeholderText:"https://"
                    echoMode:TextInput.Password
                    inputMethodHints:Qt.ImhSensitiveData|Qt.ImhNoPredictiveText
                    enabled:!pane.app.locked
                    onAccepted:if(text.trim())pane.app.fetch(text,remember.checked)
                    background:Rectangle {radius:4;color:pane.app.bg;border.color:address.activeFocus?pane.app.accent:pane.app.edge}
                }
                RowLayout {
                    visible:address.visible
                    CheckBox {id:remember;Accessible.name:pane.app.t("remember")}
                    Word { Layout.fillWidth:true;wrapMode:Text.Wrap;text:pane.app.t("remember");color:pane.app.sub }
                }
                UpButton {
                    app:pane.app
                    visible:!search.text && !app.api.busy
                    text:app.t(app.activeUrl?"refresh":"load")
                    Layout.fillWidth:true
                    enabled:!!app.activeUrl || !!address.text.trim()
                    onClicked:app.activeUrl?app.refresh():app.fetch(address.text,remember.checked)
                }
            Item {Layout.fillHeight:true;Layout.minimumHeight:0}
        }
        Word {
            visible:pane.app.compact && !pane.app.api.connected && pane.app.api.state!=="idle"
            Layout.fillWidth:true
            wrapMode:Text.Wrap
            text:pane.app.t(pane.app.api.state)
            color:pane.app.sub
        }
    }
}
