import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id:page
    required property var app
    property string category:"appearance"
    readonly property var categories:app.mobile?["appearance","connection","subscription","diagnostics","about"]:["appearance","connection","subscription","diagnostics","updates","about"]
    readonly property var codes:["auto"].concat(Object.keys(app.catalogs))
    onCategoryChanged:scroller.contentItem.contentY=0
    component Note: Word {
        Layout.fillWidth:true
        wrapMode:Text.Wrap
        color:page.app.sub
        font.pixelSize:13
    }
    component Heading: Word {
        Layout.topMargin:10
        Layout.fillWidth:true
        wrapMode:Text.Wrap
        font.pixelSize:16
        font.weight:Font.DemiBold
    }
    component Divider: Rectangle {Layout.fillWidth:true;color:page.app.edge;implicitHeight:1}
    component Toggle: Switch {
        id:sw
        required property string key
        Layout.fillWidth:true
        Layout.minimumWidth:0
        text:page.app.t(key)
        checked:page.app.opts[key]
        onToggled:{page.app.opts[key]=checked;page.app.opts.sync()}
        implicitHeight:Math.max(42,label.implicitHeight+12)
        indicator:Rectangle {
            x:sw.width-width-2
            y:(sw.height-height)/2
            implicitWidth:38
            implicitHeight:22
            radius:11
            color:sw.checked?page.app.accent:page.app.layer
            border.color:sw.visualFocus?page.app.ink:sw.checked?page.app.accent:page.app.sub
            Rectangle {
                x:sw.checked?19:3
                y:3
                width:16
                height:16
                radius:8
                color:sw.checked?page.app.contrastInk:page.app.sub
            }
        }
        leftPadding:0
        rightPadding:56
        contentItem:Word {id:label;text:sw.text;wrapMode:Text.Wrap;color:sw.enabled?page.app.ink:page.app.sub}
    }
    component NumberBox:SpinBox {
        required property string key
        Layout.fillWidth:true
        implicitHeight:42
        editable:true
        value:page.app.opts[key]
        textFromValue:function(v,locale){return String(v)}
        onValueModified:{page.app.opts[key]=value;page.app.opts.sync()}
    }
    component Choice:ComboBox {
        id:choice
        indicator:Canvas {
            width:12
            height:8
            x:choice.width-28
            y:(choice.height-height)/2
            property color pen:page.app.sub
            onPenChanged:requestPaint()
            onPaint:{
                const c=getContext("2d")
                c.reset()
                c.strokeStyle=pen
                c.lineWidth=1.6
                c.beginPath()
                c.moveTo(1,1)
                c.lineTo(6,6)
                c.lineTo(11,1)
                c.stroke()
            }
        }
        Layout.fillWidth:true
        Layout.minimumWidth:0
        implicitHeight:44
        background:Rectangle {radius:4;color:page.app.layer;border.color:parent.visualFocus?page.app.accent:page.app.edge}
    }
    Rectangle {
        id:menu
        width:page.app.compact?parent.width:Math.min(295,parent.width*.32)
        height:page.app.compact?68:parent.height
        color:page.app.side
        Choice {
            anchors.fill:parent
            anchors.margins:12
            visible:page.app.compact
            model:page.categories.map(k=>page.app.t(k))
            currentIndex:page.categories.indexOf(page.category)
            onActivated:function(i){page.category=page.categories[i]}
        }
        ColumnLayout {
            visible:!page.app.compact
            width:parent.width-32
            x:16
            y:24
            spacing:4
            Repeater {
                model:page.categories
                delegate:AbstractButton {
                    id:item
                    required property string modelData
                    Layout.fillWidth:true
                    implicitHeight:48
                    text:page.app.t(modelData)
                    onClicked:page.category=modelData
                    background:Rectangle {radius:4;color:item.modelData===page.category?page.app.tint:"transparent";border.color:item.visualFocus?page.app.accent:"transparent"}
                    contentItem:Word {leftPadding:12;text:item.text;color:item.modelData===page.category?page.app.accent:page.app.ink;font.weight:Font.Medium}
                }
            }
        }
    }
    ScrollView {
        id:scroller
        x:page.app.compact?0:menu.width
        y:page.app.compact?menu.height:0
        width:parent.width-x
        height:parent.height-y
        clip:true
        contentWidth:availableWidth
        contentHeight:form.implicitHeight+62
        ScrollBar.horizontal.policy:ScrollBar.AlwaysOff
        ColumnLayout {
            id:form
            width:Math.min(568,scroller.availableWidth-page.app.gutter*2)
            x:(scroller.availableWidth-width)/2
            y:22
            spacing:12
            Word {visible:!page.app.compact;Layout.fillWidth:true;text:page.app.t(page.category);font.pixelSize:25;font.weight:Font.DemiBold;Layout.bottomMargin:12}
            ColumnLayout {
                visible:page.category==="appearance"
                Layout.fillWidth:true
                spacing:10
                Heading {text:page.app.t("theme")}
                Choice {
                    model:["auto","light","dark"].map(k=>page.app.t(k))
                    currentIndex:Math.max(0,["auto","light","dark"].indexOf(page.app.prefs.theme))
                    onActivated:function(i){page.app.prefs.theme=["auto","light","dark"][i];page.app.prefs.sync()}
                }
                Heading {text:page.app.t("language")}
                Choice {
                    model:page.codes.map(k=>k==="auto"?page.app.t("auto"):page.app.catalogs[k].name||k)
                    currentIndex:Math.max(0,page.codes.indexOf(page.app.prefs.language))
                    onActivated:function(i){page.app.prefs.language=page.codes[i];page.app.prefs.sync()}
                }
                Note {text:page.app.t(page.app.dark?"dark":"light")+"   /   "+page.app.dict.name}
                Divider {}
                Toggle {key:"landscape"}
                Toggle {key:"dense"}
                Toggle {key:"showProtocol"}
                Toggle {key:"sortNames"}
            }
            ColumnLayout {
                visible:page.category==="connection"
                Layout.fillWidth:true
                spacing:8
                Heading {text:page.app.t("mode")}
                ModeMenu {app:page.app;Layout.fillWidth:true}
                Note {text:page.app.t(page.app.mode==="proxy"?"scope":"tunNote")}
                Heading {text:page.app.t("port")}
                NumberBox {key:"port";from:1024;to:65535;enabled:!page.app.locked}
                Toggle {key:"udp";visible:!page.app.mobile && page.app.mode==="proxy";enabled:!page.app.locked}
                Toggle {key:"localDns";visible:page.app.mode!=="proxy";enabled:!page.app.locked}
                Note {text:page.app.t("dnsHint");visible:page.app.mode!=="proxy"}
                Divider {visible:!page.app.mobile}
                Heading {visible:!page.app.mobile;text:page.app.t("components")}
                Repeater {
                    model:page.app.mobile?[]:["sing","tun2proxy"]
                    delegate:RowLayout {
                        id:helper
                        required property string modelData
                        Layout.fillWidth:true
                        Word { Layout.fillWidth:true;wrapMode:Text.Wrap;text:page.app.modeName(helper.modelData) }
                        UpButton {
                            app:page.app
                            text:app.t(app.hasHelper(helper.modelData)?"refresh":"download")
                            enabled:!app.locked && !app.updating
                            onClicked:app.api.downloadHelper(helper.modelData)
                        }
                    }
                }
                Note {visible:!page.app.mobile;text:"GitHub    SagerNet/sing-box    ·    tun2proxy/tun2proxy"}
                Note {visible:["installed","downloading","updateError"].includes(page.app.api.updateState);text:page.app.t(page.app.api.updateState)}
            }
            ColumnLayout {
                visible:page.category==="subscription"
                Layout.fillWidth:true
                spacing:10
                Note {text:page.app.opts.hideHost?page.app.t("hint"):page.app.activeUrl.split("/")[2]||page.app.t("hint")}
                UpButton {app:page.app;Layout.fillWidth:true;text:app.t(app.activeUrl?"edit":"add");enabled:!app.locked;onClicked:app.openLink()}
                Toggle {key:"hideHost"}
                Toggle {key:"onLaunch";enabled:!!page.app.prefs.subscriptionUrl}
                Note {text:page.app.t("storageNote")}
                Heading {text:page.app.t("hours")}
                NumberBox {key:"hours";from:0;to:8760}
                Note {text:page.app.t("refreshNote")}
                Divider {}
                UpButton {
                    app:page.app
                    Layout.fillWidth:true
                    enabled:!!app.activeUrl && !app.locked
                    text:app.t("clear")
                    onClicked:app.forget()
                }
            }
            ColumnLayout {
                visible:page.category==="diagnostics"
                Layout.fillWidth:true
                Toggle {key:"showLatency"}
                Toggle {key:"autoProbe";enabled:page.app.opts.showLatency}
                Note {text:page.app.t("probeHint")}
                Heading {text:page.app.t("timeout")}
                NumberBox {key:"timeout";from:1;to:15}
                UpButton {app:page.app;enabled:app.selected>=0;Layout.fillWidth:true;text:app.t("probe");onClicked:app.measure()}
                Note {text:page.app.selected<0?page.app.t("choose"):page.app.server+"    "+page.app.ms(page.app.latency)}
            }
            ColumnLayout {
                visible:page.category==="updates"
                Layout.fillWidth:true
                spacing:10
                Note {text:"XTLS/Xray-core   /   GitHub Releases"}
                Heading {text:page.app.t("days")}
                NumberBox {key:"days";from:0;to:2147483647}
                Toggle {key:"install"}
                Toggle {key:"notify"}
                UpButton {
                    app:page.app
                    Layout.fillWidth:true
                    text:app.t(app.api.updateState==="available"?"apply":"check")
                    enabled:!app.updating
                    onClicked:app.api.checkCore(app.api.updateState==="available")
                }
                Note {text:page.app.t(page.app.api.updateState)}
            }
            ColumnLayout {
                visible:page.category==="about"
                Layout.fillWidth:true
                Heading {text:"UP    /    "+Qt.application.version}
                Note {text:"Qt Quick    ·    Xray-core    ·    "+Qt.platform.os}
                Note {text:page.app.t("privacy")}
                Note {text:page.app.mobile?"UP.conf":"data/config/UP/UP.conf"}
                Note {text:"127.0.0.1:"+page.app.opts.port+"    /    SOCKS5"}
            }
        }
    }
}
