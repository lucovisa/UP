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
    property int targetRevision:0
    property string targetGroup:""
    property int targetRow:-1
    property string targetName:""
    function showUdp(){hint.open()}
    function askTun(){tun.open()}
    function askProbe(){via.open()}
    function remove(id,row,title){
        targetRevision=app.revision
        targetGroup=id
        targetRow=row
        targetName=title
        confirm.open()
    }
    function formatBytes(n){
        const units=["B","KB","MB","GB","TB","PB"]
        let i=0
        while(n>=1000 && i<5){n/=1000;i++}
        return Number(n.toFixed(1))+" "+units[i]
    }
    component Sheet:Popup {
        anchors.centerIn:Overlay.overlay
        width:Math.min(426,pane.app.width-24)
        padding:18
        modal:true
        focus:true
        background:Rectangle {color:pane.app.rowBg;radius:7;border.color:pane.app.edge}
    }
    Sheet {
        id:confirm
        contentItem:ColumnLayout {
            spacing:13
            Word {font.pixelSize:17;font.bold:true;text:pane.app.t(pane.targetRow<0?"dropGroup":"dropServer");Layout.fillWidth:true;wrapMode:Text.Wrap}
            Word {text:pane.targetName;Layout.fillWidth:true;color:pane.app.sub}
            Word {visible:pane.targetGroup!=="local" && pane.targetRow>=0;text:pane.app.t("returns");Layout.fillWidth:true;wrapMode:Text.Wrap;color:pane.app.sub}
            RowLayout {
                Layout.alignment:Qt.AlignRight
                UpButton {app:pane.app;text:app.t("close");onClicked:confirm.close()}
                UpButton {app:pane.app;text:app.t("remove");primary:true;enabled:!app.locked && pane.targetRevision===app.revision;onClicked:{confirm.close();app.removeItem(pane.targetGroup,pane.targetRow)}}
            }
        }
    }
    Sheet {
        id:hint
        contentItem:ColumnLayout {
            spacing:16
            Word {text:pane.app.t("udpProbe");Layout.fillWidth:true;wrapMode:Text.Wrap}
            UpButton {app:pane.app;text:app.t("close");Layout.alignment:Qt.AlignRight;onClicked:hint.close()}
        }
    }
    Sheet {
        id:via
        contentItem:ColumnLayout {
            spacing:13
            Word {font.pixelSize:17;font.bold:true;text:pane.app.t("probe");Layout.fillWidth:true;wrapMode:Text.Wrap}
            Word {text:pane.app.t("onlineProbe");Layout.fillWidth:true;wrapMode:Text.Wrap}
            RowLayout {
                Layout.alignment:Qt.AlignRight
                UpButton {app:pane.app;text:app.t("close");onClicked:via.close()}
                UpButton {app:pane.app;text:app.t("continueBtn");primary:true;enabled:app.canProbe && app.api.connected;onClicked:{via.close();app.measure("",true)}}
            }
        }
    }
    Sheet {
        id:tun
        contentItem:ColumnLayout {
            spacing:14
            Word {font.pixelSize:18;font.bold:true;text:pane.app.t("configureTun");Layout.fillWidth:true;wrapMode:Text.Wrap}
            Word {text:pane.app.t("tunConfirm");Layout.fillWidth:true;wrapMode:Text.Wrap}
            RowLayout {
                Layout.alignment:Qt.AlignRight
                UpButton {app:pane.app;text:app.t("close");onClicked:{app.afterSetup=false;tun.close()}}
                UpButton {app:pane.app;text:app.t("continueBtn");primary:true;enabled:!app.locked;onClicked:{tun.close();app.api.setupTun()}}
            }
        }
    }
    component Mini: AbstractButton {
        id:mini
        required property string glyph
        property int angle:0
        Layout.preferredWidth:31
        Layout.preferredHeight:34
        opacity:enabled?1:.4
        Accessible.name:text
        ToolTip.text:text
        ToolTip.visible:hovered && !pane.app.mobile
        ToolTip.delay:350
        background:Rectangle {radius:4;color:mini.down||mini.hovered?pane.app.layer:"transparent"}
        NavIcon {
            anchors.centerIn:parent
            shape:mini.glyph
            rotation:mini.angle
            Behavior on rotation {NumberAnimation {duration:pane.app.opts.motion?130:0}}
            pen:mini.hovered?pane.app.ink:pane.app.sub
            width:18;height:18
        }
    }
    component GroupBar:Column {
        id:bar
        required property string group
        property var info:pane.app.details(group)
        readonly property bool remote:group!=="local"
        readonly property bool folded:!!pane.app.collapsed[group] && !search.text
        readonly property double used:Number(info.download||0)+Number(info.upload||0)
        readonly property bool usage:info.total!==undefined || info.download!==undefined || info.upload!==undefined
        readonly property string label:pane.app.displayName(group)
        readonly property bool narrow:width<360
        width:list.width-7
        topPadding:5
        Rectangle {
            width:parent.width
            height:top.implicitHeight+12
            color:pane.app.side
            RowLayout {
                id:top
                anchors.left:parent.left;anchors.right:parent.right
                anchors.verticalCenter:parent.verticalCenter
                anchors.margins:4
                spacing:0
                AbstractButton {
                    id:fold
                    Layout.fillWidth:true
                    Layout.minimumWidth:0
                    Layout.preferredHeight:heading.implicitHeight+6
                    Accessible.name:bar.label
                    onClicked:{search.clear();pane.app.toggleGroup(bar.group)}
                    contentItem:RowLayout {
                        spacing:5
                        NavIcon {
                            shape:"next";pen:pane.app.sub
                            Layout.preferredWidth:19;Layout.preferredHeight:19
                            rotation:bar.folded?0:90
                            Behavior on rotation {NumberAnimation {duration:pane.app.opts.motion?140:0}}
                        }
                        ColumnLayout {
                            id:heading
                            spacing:3
                            Layout.fillWidth:true
                            Layout.minimumWidth:0
                            RowLayout {
                                spacing:7
                                Word {Layout.fillWidth:true;text:bar.label;font.bold:true;font.pixelSize:15}
                                Word {visible:!bar.narrow && !!bar.info.count;text:String(bar.info.count||0);font.pixelSize:13;color:pane.app.sub}
                            }
                            Word {
                                visible:bar.remote
                                Layout.fillWidth:true
                                font.pixelSize:12
                                color:pane.app.sub
                                text:bar.info.loaded?Qt.formatDateTime(new Date(bar.info.loaded),bar.narrow?"dd.MM hh:mm":"dd.MM.yyyy hh:mm")+(pane.app.opts.hours?"   ·   "+(bar.narrow?"":pane.app.t("autoRefresh")+" ")+pane.app.opts.hours+" "+pane.app.t("hourShort"):""):pane.app.t("loadSaved")
                            }
                        }
                    }
                }
                Mini {visible:bar.remote;glyph:"refresh";text:pane.app.t("refresh");enabled:!pane.app.locked;onClicked:pane.app.refresh(bar.group)}
                Mini {
                    visible:!!bar.info.count && !pane.app.api.connected
                    glyph:"ping";text:pane.app.t("firstPing");enabled:pane.app.canProbe
                    onClicked:pane.app.measure(bar.group)
                }
                Mini {glyph:"more";text:pane.app.t("more");onClicked:{pane.targetGroup=bar.group;pane.targetName=bar.label;groupActions.popup()}}
            }
        }
        Rectangle {
            width:parent.width
            visible:bar.remote && (bar.usage || !!bar.info.expire || !!bar.info.notice)
            height:metadata.implicitHeight+15
            color:pane.app.dark?"#2d2e39":"#e7e8f6"
            ColumnLayout {
                id:metadata
                anchors.left:parent.left;anchors.right:parent.right
                anchors.verticalCenter:parent.verticalCenter
                anchors.margins:12
                spacing:6
                RowLayout {
                    visible:bar.usage||!!bar.info.expire
                    Layout.fillWidth:true
                    spacing:8
                    Rectangle {
                        visible:bar.usage
                        Layout.fillWidth:true
                        implicitHeight:22
                        Layout.minimumWidth:0
                        radius:5
                        color:pane.app.dark?"#22232c":"#f7f8ff"
                        border.color:pane.app.dark?"#7074a1":"#b3b4e7"
                        Rectangle {
                            width:Math.max(0,parent.width-2)*(bar.info.total?Math.min(1,bar.used/bar.info.total):0)
                            height:parent.height-2
                            x:1;y:1;radius:4;color:pane.app.accent;opacity:.34
                        }
                        Word {
                            anchors.centerIn:parent
                            width:Math.max(1,parent.width-6)
                            horizontalAlignment:Text.AlignHCenter
                            font.pixelSize:12
                            text:pane.formatBytes(bar.used)+" / "+(bar.info.total?pane.formatBytes(bar.info.total):bar.info.total===0?"∞":"?")
                        }
                    }
                    Word {visible:!!bar.info.expire && (!bar.narrow || !bar.usage);text:bar.expiry;font.pixelSize:12}
                }
                Word {visible:!!bar.info.expire && bar.narrow && bar.usage;text:bar.expiry;font.pixelSize:12;Layout.fillWidth:true}
                Word {
                    Layout.fillWidth:true
                    visible:!!bar.info.notice
                    text:bar.info.notice||""
                    horizontalAlignment:Text.AlignHCenter
                    wrapMode:Text.Wrap
                    maximumLineCount:5
                    font.pixelSize:13
                    lineHeight:1.13
                }
            }
        }
        readonly property string expiry:info.expire?pane.app.t("expires")+" "+Qt.formatDate(new Date(info.expire),"dd.MM.yyyy"):""
    }
    function showActions(){actions.open()}
    function clear(){search.clear()}
    function focusSearch(){search.forceActiveFocus()}
    ColumnLayout {
        anchors.fill:parent
        anchors.margins:pane.app.gutter
        spacing:8
        Word {text:pane.app.t("servers");font.pixelSize:pane.app.modValues.titleSize || 23;Layout.fillWidth:true;Layout.bottomMargin:3}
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
                    enabled:modelData==="more"||pane.app.canProbe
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
        Menu {
            id:groupActions
            width:Math.min(pane.width-2*pane.app.gutter,256)
            padding:5
            background:Rectangle {radius:6;color:pane.app.rowBg;border.color:pane.app.edge}
            ActionItem {
                text:pane.app.t("edit")
                visible:pane.targetGroup!=="local"
                height:visible?implicitHeight:0
                enabled:!pane.app.locked
                onTriggered:{pane.app.activateGroup(pane.targetGroup);pane.app.openLink(true)}
            }
            ActionItem {text:pane.app.t("remove");enabled:!pane.app.locked;onTriggered:pane.remove(pane.targetGroup,-1,pane.targetName)}
        }
        ListView {
            id:list
            Layout.fillWidth:true
            Layout.fillHeight:true
            Layout.minimumHeight:0
            clip:true
            model:pane.app.api.serversModel
            section.property:"groupId"
            section.delegate:GroupBar {required property string section;group:section}
            footer:Column {
                width:list.width
                Repeater {
                    model:{
                        const epoch=pane.app.revision
                        return search.text?[]:pane.app.groups.filter(g=>!pane.app.api.groupInfo(g.id).count)
                    }
                    delegate:GroupBar {required property var modelData;group:modelData.id}
                }
            }
            ScrollBar.vertical:ScrollBar {}
            delegate:AbstractButton {
                id:row
                required property string groupId
                required property string serverId
                readonly property bool folded:!!pane.app.collapsed[groupId] && !search.text
                visible:!folded
                required property string title
                required property string transportHint
                required property int latencyMs
                readonly property bool chosen:pane.app.selected===Number(serverId)-1
                width:list.width-7
                readonly property int normalHeight:pane.app.opts.showProtocol && !pane.app.hideDetails ? 54 : 46
                height:folded ? 0 : pane.app.opts.dense ? 40 : (pane.app.modValues.rowHeight || normalHeight)
                enabled:!pane.app.locked
                Accessible.name:title
                onClicked:{if(groupId!=="local")pane.app.activateGroup(groupId);pane.app.choose(Number(serverId)-1,title,transportHint,latencyMs)}
                background:Rectangle {
                    color:row.chosen?pane.app.tint:pane.app.rowBg
                    Rectangle {visible:row.chosen;anchors.left:parent.left;width:3;height:parent.height;radius:1.5;color:pane.app.accent}
                    Rectangle {anchors.bottom:parent.bottom;width:parent.width;height:1;color:pane.app.edge}
                }
                contentItem:RowLayout {
                    spacing:10
                    ServerMark {
                        app:pane.app
                        title:row.title
                        Layout.leftMargin:12
                        implicitWidth:pane.app.modValues.flagSize || 23
                        implicitHeight:implicitWidth
                    }
                    ColumnLayout {
                        Layout.fillWidth:true
                        Layout.minimumWidth:0
                        spacing:2
                        Word {Layout.fillWidth:true;text:pane.app.cleanTitle(row.title);color:pane.app.ink;font.pixelSize:pane.app.modValues.serverSize || pane.app.font.pixelSize}
                        Word {Layout.fillWidth:true;visible:pane.app.opts.showProtocol && !pane.app.opts.dense && !pane.app.hideDetails;text:row.transportHint;color:pane.app.sub;font.pixelSize:14}
                    }
                    Word {visible:pane.app.opts.showLatency && row.latencyMs!==-1;text:pane.app.ms(row.latencyMs);color:pane.app.sub;font.pixelSize:14}
                    Mini {
                        glyph:"remove"
                        Layout.rightMargin:4
                        text:pane.app.t("remove")
                        onClicked:pane.remove(row.groupId,Number(row.serverId)-1,pane.app.cleanTitle(row.title))
                    }
                }
            }
        }
    }
    ColumnLayout {
        anchors.centerIn:parent
        width:parent.width-pane.app.gutter*2
        visible:!list.count && (search.text.length>0 || !pane.app.groups.length)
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
