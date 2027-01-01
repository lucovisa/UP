import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id:page
    required property var app
    property string category:"root"
    readonly property var codes:["auto"].concat(Object.keys(app.catalogs))
    readonly property var themes:["auto","light","dark"]
    contentWidth:availableWidth
    contentHeight:form.implicitHeight+app.gutter*2
    clip:true
    onCategoryChanged:contentItem.contentY=0
    component Section:Word {
        Layout.fillWidth:true
        Layout.topMargin:15
        Layout.bottomMargin:7
        font.weight:Font.Medium
        wrapMode:Text.Wrap
    }
    component RowOption:OptionRow {app:page.app}
    component Toggle:RowOption {label:app.t(key)}
    component Note:Word {Layout.fillWidth:true;wrapMode:Text.Wrap;color:page.app.sub;Layout.topMargin:9}
    ColumnLayout {
        id:form
        x:page.app.gutter
        y:x
        width:page.availableWidth-x*2
        spacing:0
        RowLayout {
            Layout.fillWidth:true
            AbstractButton {
                visible:page.category!=="root"
                implicitWidth:30
                implicitHeight:32
                onClicked:page.category="root"
                Accessible.name:page.app.t("settings")
                NavIcon {shape:"back";anchors.centerIn:parent;pen:page.app.ink}
            }
            Word {text:page.app.t(page.category==="root"?"settings":page.category);Layout.fillWidth:true;font.pixelSize:23;wrapMode:Text.Wrap}
        }
        ColumnLayout {
            visible:page.category==="root"
            Layout.fillWidth:true
            spacing:0
            Section {text:page.app.t("interface")}
            RowOption {
                kind:"select"
                label:app.t("language")
                choices:page.codes.map(k=>k==="auto"?app.t("auto"):app.catalogs[k].name||k)
                index:Math.max(0,page.codes.indexOf(app.prefs.language))
                onPicked:function(i){app.prefs.language=page.codes[i];app.prefs.sync()}
            }
            RowOption {
                kind:"select"
                label:app.t("theme")
                choices:page.themes.map(k=>app.t(k))
                index:Math.max(0,page.themes.indexOf(app.prefs.theme))
                onPicked:function(i){app.prefs.theme=page.themes[i];app.prefs.sync()}
            }
            RowOption {label:app.t("interface");onInvoked:page.category="appearance"}
            Section {text:page.app.t("tunnelSettings")}
            RowOption {label:app.t("mode");onInvoked:page.category="connection"}
            RowOption {label:app.t("applications");onInvoked:page.category="applications"}
            Toggle {key:"mux";visible:!app.mobile;enabled:!app.locked}
            RowOption {
                kind:"select"
                label:app.t("preferredIp")
                choices:[app.t("auto"),"IPv4","IPv6"]
                index:app.opts.ip
                visible:!app.mobile
                enabled:!app.locked
                onPicked:function(i){app.opts.ip=i;app.opts.sync()}
            }
            RowOption {label:"Inbounds";onInvoked:page.category="inbound"}
            Section {text:page.app.t("advanced")}
            RowOption {visible:!app.mobile;label:app.t("updates");onInvoked:page.category="updates"}
            RowOption {label:app.t("subscription");onInvoked:page.category="subscription"}
            RowOption {label:app.t("ping");onInvoked:page.category="diagnostics"}
            Section {text:page.app.t("other")}
            RowOption {label:app.t("logs");onInvoked:app.tab=4}
            RowOption {label:app.t("reset");warning:true;enabled:!app.locked&&!app.updating;onInvoked:confirm.open()}
            Section {text:page.app.t("about")}
            RowOption {label:app.t("faq");onInvoked:page.category="faq"}
            RowOption {label:app.t("schemes");onInvoked:page.category="schemes"}
            RowOption {label:app.t("about");onInvoked:app.tab=5}
        }
        ColumnLayout {
            visible:page.category==="appearance"
            Layout.fillWidth:true
            spacing:0
            Section {text:page.app.t(page.app.dark?"dark":"light")+"   /   "+page.app.dict.name}
            Toggle {key:"dense"}
            Toggle {key:"showProtocol"}
            Toggle {key:"sortNames"}
            Toggle {key:"hideHost"}
        }
        ColumnLayout {
            visible:page.category==="connection"
            Layout.fillWidth:true
            spacing:0
            Section {text:page.app.t("mode")}
            RowOption {kind:"mode";label:app.t("mode")}
            Toggle {key:"localDns";enabled:!app.locked;visible:app.mode!=="proxy"}
            Note {text:page.app.t(page.app.mode==="proxy"?"scope":"tunNote")}
            Note {text:page.app.t("dnsHint");visible:page.app.mode!=="proxy"}
            Section {visible:!page.app.mobile;text:page.app.t("components")}
            Repeater {
                model:page.app.mobile?[]:["sing","tun2proxy"]
                delegate:RowOption {
                    required property string modelData
                    label:app.modeName(modelData)
                    hint:app.t(app.hasHelper(modelData)?"refresh":"download")
                    enabled:!app.locked&&!app.updating
                    onInvoked:app.api.downloadHelper(modelData)
                }
            }
            Note {visible:!page.app.mobile;text:"GitHub    SagerNet/sing-box    ·    tun2proxy/tun2proxy"}
            Note {text:page.app.t(page.app.api.updateState)}
        }
        ColumnLayout {
            visible:["applications","inbound","schemes","faq"].includes(page.category)
            Layout.fillWidth:true
            spacing:0
            Section {text:"SOCKS5"}
            RowOption {label:app.t("proxy");kind:"text";value:"127.0.0.1:"+app.opts.port}
            RowOption {visible:page.category==="inbound";key:"port";label:app.t("port");kind:"number";low:1024;enabled:!app.locked}
            Toggle {visible:page.category==="inbound"&&!app.mobile;key:"udp";enabled:!app.locked}
            Note {text:page.app.t("scope")}
            Note {text:page.app.t("privacy")}
            Section {visible:page.category==="faq"||page.category==="schemes";text:page.app.t("schemes")}
            Note {visible:page.category==="faq"||page.category==="schemes";text:"HTTPS   /   VLESS   ·   Trojan   ·   VMess\nTCP   ·   WS   ·   gRPC\nTLS   ·   Reality"}
            Note {visible:page.category==="faq";text:page.app.t("hint")+"\n\n"+page.app.t("tunNote")+"\n\n"+page.app.t("probeHint")}
        }
        ColumnLayout {
            visible:page.category==="subscription"
            spacing:0
            Layout.fillWidth:true
            Section {text:page.app.name||(!page.app.opts.hideHost && page.app.activeUrl.split("/")[2])||page.app.t("subscription")}
            RowOption {label:app.t(app.activeUrl?"edit":"add");enabled:!app.locked;onInvoked:app.openLink()}
            Toggle {key:"onLaunch";enabled:!!app.prefs.subscriptionUrl}
            RowOption {label:app.t("hours");kind:"number";key:"hours";high:8760}
            RowOption {label:app.t("clear");warning:true;enabled:!!app.activeUrl&&!app.locked;onInvoked:app.forget()}
            Note {text:page.app.t("storageNote")+" "+page.app.t("refreshNote")}
        }
        ColumnLayout {
            visible:page.category==="diagnostics"
            spacing:0
            Layout.fillWidth:true
            Section {text:"TCP"}
            Toggle {key:"showLatency"}
            Toggle {key:"autoProbe";enabled:app.opts.showLatency}
            RowOption {label:app.t("timeout");kind:"number";key:"timeout";low:1;high:15}
            RowOption {label:app.t("probe");hint:app.selected<0?app.t("choose"):app.server+"   "+app.ms(app.latency);enabled:app.selected>=0;onInvoked:app.measure()}
            Note {text:page.app.t("probeHint")}
        }
        ColumnLayout {
            visible:page.category==="updates"
            Layout.fillWidth:true
            spacing:0
            Section {text:"XTLS/Xray-core   /   GitHub Releases"}
            RowOption {label:app.t("days");kind:"number";key:"days";high:2147483647}
            Toggle {key:"install"}
            Toggle {key:"notify"}
            RowOption {label:app.t(app.api.updateState==="available"?"apply":"check");enabled:!app.updating;onInvoked:app.api.checkCore(app.api.updateState==="available")}
            Note {text:page.app.t(page.app.api.updateState)}
        }
    }
    Popup {
        id:confirm
        anchors.centerIn:Overlay.overlay
        modal:true
        width:Math.min(360,page.app.width-28)
        padding:18
        background:Rectangle {color:page.app.rowBg;border.color:page.app.edge}
        contentItem:ColumnLayout {
            Word {Layout.fillWidth:true;text:page.app.t("confirm");wrapMode:Text.Wrap}
            RowLayout {
                UpButton {app:page.app;text:app.t("close");onClicked:confirm.close()}
                UpButton {app:page.app;primary:true;text:app.t("reset");onClicked:{app.reset();confirm.close()}}
            }
        }
    }
}
