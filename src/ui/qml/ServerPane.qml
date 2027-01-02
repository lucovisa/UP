import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id:pane
    required property var app
    function showExport(){exportDialog.open()}
    Popup {
        id:exportDialog
        anchors.centerIn:Overlay.overlay
        width:Math.min(450,pane.app.width-24)
        padding:18
        modal:true
        focus:true
        background:Rectangle {color:pane.app.rowBg;radius:6;border.color:pane.app.edge}
        contentItem:ColumnLayout {
            spacing:16
            Word {text:pane.app.t("export");font.pixelSize:18;Layout.fillWidth:true;wrapMode:Text.Wrap}
            Word {text:pane.app.exportResult || (pane.app.t("exportWarn")+(pane.app.opts.localAuth?"\n\n"+pane.app.t("exportAuth"):""));Layout.fillWidth:true;wrapMode:Text.Wrap}
            RowLayout {
                Layout.alignment:Qt.AlignRight
                UpButton {app:pane.app;text:app.t("close");onClicked:exportDialog.close()}
                UpButton {
                    app:pane.app
                    visible:!app.exportResult
                    enabled:!app.locked && !app.exporting && app.selected>=0 && !app.hideDetails
                    text:app.t("save")
                    primary:true
                    onClicked:{
                        exportDialog.close()
                        app.exporting=true
                        app.api.exportProfile(app.selected,app.opts.port,app.opts.localAuth)
                    }
                }
            }
        }
    }
    function showActions(){actions.open()}
    function clear(){search.clear()}
    function focusSearch(){search.forceActiveFocus()}
    ColumnLayout {
        anchors.fill:parent
        anchors.margins:pane.app.gutter
        spacing:8
        Word {text:pane.app.t("servers");font.pixelSize:23;Layout.bottomMargin:3}
        RowLayout {
            Layout.fillWidth:true
            spacing:4
            TextField {
                id:search
                implicitHeight:39
                Layout.fillWidth:true
                Layout.minimumWidth:0
                leftPadding:11
                rightPadding:37
                placeholderText:pane.app.t("search")
                color:pane.app.ink
                placeholderTextColor:pane.app.sub
                onTextChanged:pane.app.api.search(text)
                background:Rectangle {color:pane.app.side;radius:3;border.color:search.activeFocus?pane.app.accent:pane.app.sub}
                AbstractButton {
                    anchors.right:parent.right
                    height:parent.height
                    width:37
                    onClicked:{search.clear();search.forceActiveFocus()}
                    Accessible.name:pane.app.t("search")
                    NavIcon {anchors.centerIn:parent;shape:search.text?"close":"search";pen:pane.app.sub}
                }
            }
            Repeater {
                model:["ping","more"]
                delegate:AbstractButton {
                    id:tool
                    required property string modelData
                    implicitWidth:27
                    implicitHeight:36
                    enabled:modelData==="more"||(pane.app.tcpProbe && pane.app.selected>=0&&!pane.app.locked)
                    opacity:enabled?1:.4
                    text:pane.app.t(modelData==="ping"?"probe":"more")
                    ToolTip.text:text
                    ToolTip.visible:hovered
                    onClicked:modelData==="ping"?pane.app.measure():actions.open()
                    NavIcon {anchors.centerIn:parent;shape:tool.modelData;pen:pane.app.sub}
                }
            }
        }
        component ActionItem:MenuItem {
            id:item
            implicitHeight:Math.max(36,contentItem.implicitHeight+12)
            leftPadding:11
            rightPadding:11
            contentItem:Word {
                text:item.text
                color:item.enabled?pane.app.ink:pane.app.sub
                opacity:item.enabled?1:.7
                wrapMode:Text.Wrap
            }
            background:Rectangle {
                radius:3
                color:item.enabled && (item.highlighted || item.hovered || item.visualFocus)?pane.app.tint:"transparent"
            }
        }
        Menu {
            id:actions
            width:Math.min(pane.width-2*pane.app.gutter,264)
            x:Math.max(0,pane.width-width-2*pane.app.gutter)
            y:search.parent.y+search.height+5
            padding:5
            background:Rectangle {radius:6;color:pane.app.rowBg;border.color:pane.app.edge}
            enter:Transition {NumberAnimation {property:"opacity";from:0;to:1;duration:pane.app.opts.motion?100:0}}
            ActionItem { text:pane.app.t("add");enabled:!pane.app.locked;onTriggered:pane.app.openLink() }
            ActionItem { text:pane.app.t("refresh");enabled:!!pane.app.activeUrl&&!pane.app.locked;onTriggered:pane.app.refresh() }
            ActionItem {
                text:pane.app.t("export")
                visible:!pane.app.mobile
                enabled:!pane.app.mobile && pane.app.selected>=0 && !pane.app.hideDetails && !pane.app.locked && !pane.app.exporting
                onTriggered:{pane.app.exportResult="";pane.showExport()}
            }
            ActionItem { text:pane.app.t("subscription");onTriggered:pane.app.openSettings("subscription") }
        }
        ListView {
            id:list
            Layout.fillWidth:true
            Layout.fillHeight:true
            Layout.minimumHeight:0
            clip:true
            model:pane.app.api.serversModel
            ScrollBar.vertical:ScrollBar {}
            delegate:AbstractButton {
                id:row
                required property string serverId
                required property string title
                required property string transportHint
                required property int latencyMs
                readonly property bool chosen:pane.app.selected===Number(serverId)-1
                width:list.width-7
                height:pane.app.opts.dense?40:pane.app.opts.showProtocol && !pane.app.hideDetails?54:46
                enabled:!pane.app.locked
                Accessible.name:title
                onClicked:pane.app.choose(Number(serverId)-1,title,transportHint,latencyMs)
                background:Rectangle {
                    color:row.chosen?pane.app.tint:pane.app.rowBg
                    Rectangle {visible:row.chosen;anchors.left:parent.left;width:3;height:parent.height;radius:1.5;color:pane.app.accent}
                    Rectangle {anchors.bottom:parent.bottom;width:parent.width;height:1;color:pane.app.edge}
                }
                contentItem:RowLayout {
                    spacing:10
                    ServerMark {app:pane.app;title:row.title;Layout.leftMargin:12}
                    ColumnLayout {
                        Layout.fillWidth:true
                        Layout.minimumWidth:0
                        spacing:2
                        Word {Layout.fillWidth:true;text:pane.app.cleanTitle(row.title);color:pane.app.ink}
                        Word {Layout.fillWidth:true;visible:pane.app.opts.showProtocol && !pane.app.opts.dense && !pane.app.hideDetails;text:row.transportHint;color:pane.app.sub;font.pixelSize:14}
                    }
                    Word {visible:pane.app.opts.showLatency && row.latencyMs!==-1;text:pane.app.ms(row.latencyMs);color:pane.app.sub;font.pixelSize:14}
                    NavIcon {shape:"next";pen:pane.app.sub;Layout.preferredWidth:14;Layout.preferredHeight:14;Layout.rightMargin:12}
                }
            }
        }
    }
    ColumnLayout {
        anchors.centerIn:parent
        width:parent.width-pane.app.gutter*2
        visible:!list.count
        spacing:16
        Word {Layout.fillWidth:true;horizontalAlignment:Text.AlignHCenter;color:pane.app.sub;text:pane.app.t(search.text?"nothing":pane.app.api.busy?"loading":pane.app.activeUrl?"loadSaved":"none");wrapMode:Text.Wrap}
        UpButton {
            app:pane.app
            visible:app.compact && !search.text && !app.api.busy
            Layout.alignment:Qt.AlignHCenter
            text:app.t(app.activeUrl?"refresh":"add")
            onClicked:app.activeUrl?app.refresh():app.openLink()
        }
        Word {Layout.fillWidth:true;visible:pane.app.compact;text:pane.app.notice;wrapMode:Text.Wrap;color:pane.app.sub}
    }
}
