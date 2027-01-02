import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id:page
    required property var app
    property string category:"root"
    property bool showingPassword:false
    readonly property bool allowReveal:enabled && visible && category==="inbound" && app.active && app.opts.localAuth
    onAllowRevealChanged:if(!allowReveal)showingPassword=false
    Timer {interval:30000;running:page.showingPassword;onTriggered:page.showingPassword=false}
    readonly property var codes:["auto"].concat(Object.keys(app.catalogs))
    readonly property var themes:["auto","light","dark"]
    contentWidth:availableWidth
    contentHeight:form.implicitHeight+app.gutter*2
    clip:true
    onCategoryChanged:{
        contentItem.contentY=0
        if(visible && app.opts.motion)slide.restart()
    }
    NumberAnimation {id:slide;target:form;property:"opacity";from:.45;to:1;duration:155;easing.type:Easing.OutQuad}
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
        Note {
            visible:page.app.opts.manualNetwork && ["subscription","diagnostics","appUpdates","updates"].includes(page.category)
            text:page.app.t("manualNote")
            Layout.bottomMargin:12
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
                onPicked:function(i){app.setOption("language",page.codes[i])}
            }
            RowOption {
                kind:"select"
                label:app.t("theme")
                choices:page.themes.map(k=>app.t(k))
                index:Math.max(0,page.themes.indexOf(app.prefs.theme))
                onPicked:function(i){app.setOption("theme",page.themes[i])}
            }
            RowOption {label:app.t("interface");onInvoked:page.category="appearance"}
            RowOption {visible:!!page.app.mods && !page.app.mobile;label:app.t("mods");onInvoked:page.category="mods"}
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
                onPicked:function(i){app.setOption("ip",i)}
            }
            RowOption {label:app.t("inbound");onInvoked:page.category="inbound"}
            Section {text:page.app.t("advanced")}
            RowOption {label:app.t("appUpdates");onInvoked:page.category="appUpdates"}
            RowOption {visible:!app.mobile;label:app.t("updates");onInvoked:page.category="updates"}
            RowOption {label:app.t("subscription");onInvoked:page.category="subscription"}
            RowOption {label:app.t("audit");onInvoked:page.category="audit"}
            RowOption {label:app.t("ping");onInvoked:page.category="diagnostics"}
            Section {text:page.app.t("other")}
            RowOption {label:app.t("logs");onInvoked:app.tab=4}
            RowOption {label:app.t("reset");warning:true;enabled:!app.locked&&!app.updating&&!app.checkingApp;onInvoked:confirm.open()}
            Section {text:page.app.t("about")}
            RowOption {label:app.t("faq");onInvoked:page.category="faq"}
            RowOption {label:app.t("schemes");onInvoked:page.category="schemes"}
            RowOption {label:app.t("about");onInvoked:app.tab=5}
        }
        ColumnLayout {
            visible:page.category==="mods" && !!page.app.mods
            Layout.fillWidth:true
            spacing:0
            Section {text:"data/mods/"}
            RowOption {label:app.t("modReload");onInvoked:page.app.mods.refresh()}
            Note {
                visible:!!page.app.mods && !!page.app.mods.warning
                text:visible ? page.app.t(page.app.mods.warning) : ""
            }
            Note {
                visible:!!page.app.mods && !page.app.mods.entries.length && !page.app.mods.warning
                text:page.app.t("modEmpty")
            }
            Repeater {
                model:page.category==="mods" && page.app.mods ? page.app.mods.entries : []
                delegate:RowOption {
                    required property var modelData
                    kind:modelData.error ? "text" : "switch"
                    warning:!!modelData.error
                    label:modelData.error ? modelData.id : modelData.name + (modelData.version ? "  " + modelData.version : "") + "  (" + modelData.id + ")"
                    value:modelData.error ? page.app.t(modelData.error) : ""
                    checked:modelData.enabled
                    onFlipped:function(on){page.app.mods.setEnabled(modelData.id,on)}
                }
            }
        }
        ColumnLayout {
            visible:page.category==="appearance"
            Layout.fillWidth:true
            spacing:0
            Item {implicitHeight:12}
            RowOption {
                visible:!app.mobile
                label:app.t("brandedLauncher")
                kind:"switch"
                checked:app.prefs.brandedLauncher
                onFlipped:function(on){
                    app.logoError=!app.api.desktopLogo(on)
                    if(!app.logoError){app.prefs.brandedLauncher=on;app.prefs.sync()}
                }
            }
            Note {visible:page.app.logoError;text:page.app.t("logoError")}
            Toggle {key:"motion"}
            Toggle {key:"dense"}
            Toggle {key:"showProtocol"}
            Toggle {key:"sortNames"}
            Toggle {key:"hideHost"}
        }
        ColumnLayout {
            visible:page.category==="connection"
            Layout.fillWidth:true
            spacing:0
            Item {implicitHeight:12}
            RowOption {kind:"mode";label:app.t("mode")}
            Toggle {key:"localDns";enabled:!app.locked;visible:app.mode!=="proxy"}
            RowOption {
                visible:!app.mobile
                label:app.t("configureTun")
                enabled:!app.locked
                onInvoked:app.requestSetup()
            }
            Note {visible:!page.app.mobile && page.app.api.state.startsWith("tun");text:page.app.t(page.app.api.state)}
            Section {visible:!page.app.mobile;text:page.app.t("components")}
            Repeater {
                model:page.app.mobile?[]:["sing","tun2proxy"]
                delegate:RowOption {
                    required property string modelData
                    label:app.modeName(modelData)+"    "+app.t(app.hasHelper(modelData)?"refresh":"download")
                    enabled:!app.locked&&!app.updating
                    onInvoked:app.api.downloadHelper(modelData)
                }
            }
            Note {visible:!!page.app.api.updateState;text:page.app.t(page.app.api.updateState)}
        }
        ColumnLayout {
            visible:["applications","inbound","schemes","faq"].includes(page.category)
            Layout.fillWidth:true
            spacing:0
            Item {implicitHeight:12;visible:page.category==="inbound"}
            Section {text:page.app.t("inbound");visible:page.category!=="inbound"}
            RowOption {label:"SOCKS5";kind:"text";value:"127.0.0.1:"+app.opts.port}
            RowOption {visible:page.category==="inbound";key:"port";label:app.t("port");kind:"number";low:1024;enabled:!app.locked}
            Toggle {visible:page.category==="inbound"&&!app.mobile;key:"udp";enabled:!app.locked && (!app.opts.localAuth || app.opts.udp)}
            Toggle {
                visible:page.category==="inbound"
                key:"localAuth"
                enabled:!app.locked && !app.exporting && (app.opts.localAuth || (app.mode==="proxy" && !app.opts.udp))
            }
            Note {
                visible:page.category==="inbound" && (page.app.mode!=="proxy" || page.app.opts.udp)
                text:page.app.t("authConflict")
            }
            Note {
                visible:page.category==="inbound" && !page.app.opts.localAuth && page.app.mode==="proxy" && !page.app.opts.udp
                text:page.app.t("openPort")
            }
            ColumnLayout {
                visible:page.category==="inbound" && page.app.opts.localAuth
                Layout.fillWidth:true
                spacing:0
                RowOption {label:app.t("username");kind:"text";value:"up"}
                RowOption {
                    label:app.t(page.showingPassword?"hidePassword":"showPassword")
                    onInvoked:page.showingPassword=page.allowReveal && !page.showingPassword
                }
                TextField {
                    visible:page.showingPassword && page.allowReveal
                    Layout.fillWidth:true
                    Layout.minimumWidth:0
                    readOnly:true
                    selectByMouse:true
                    inputMethodHints:Qt.ImhSensitiveData|Qt.ImhNoPredictiveText
                    color:page.app.ink
                    text:visible?page.app.api.sessionPassword():""
                    padding:12
                    font.family:"monospace"
                    background:Rectangle {color:page.app.layer}
                }
                Note {text:page.app.t("authNote")}
            }
            Note {visible:page.category==="faq";text:page.app.t("scope")}
            Note {visible:page.category==="faq";text:page.app.t("privacy")}
            Section {visible:page.category==="faq"||page.category==="schemes";text:page.app.t("schemes")}
            Note {visible:page.category==="faq"||page.category==="schemes";text:"VLESS   ·   Trojan   ·   VMess   ·   Shadowsocks / 2022   ·   Hysteria 2\nTCP   ·   WS   ·   gRPC   ·   XHTTP   ·   QUIC\nTLS   ·   Reality   ·   AEAD\nHTTPS   ·   Base64   ·   JSON / JSONL   ·   SIP008   ·   QR\nvpn://   (Xray, Shadowsocks)"+(page.app.mobile?"":"   ·   Clash YAML")}
            Note {visible:page.category==="faq";text:["hint","storageNote","refreshNote","tunNote","dnsHint","probeHint","auditNote","counterHint"].map(k=>page.app.t(k)).join("\n\n")}
        }
        ColumnLayout {
            visible:page.category==="subscription"
            spacing:0
            Layout.fillWidth:true
            Section {text:page.app.name||(!page.app.opts.hideHost && (page.app.activeUrl.split("/")[2]||"").split(/[?#]/)[0])||page.app.t("subscription")}
            RowOption {label:app.t(app.activeUrl?"edit":"add");enabled:!app.locked;onInvoked:app.openLink(!!app.activeUrl)}
            Section {visible:!!page.app.vault;text:page.app.t("vaultTitle")}
            Note {visible:page.app.legacyFeeds;text:page.app.t("vaultLegacy");Layout.bottomMargin:10}
            VaultFields {
                id:protection
                app:page.app
                visible:!!app.vault && !app.vault.ready
                enabled:!app.locked
                onAccepted:submit()
            }
            RowOption {
                visible:!!app.vault && !app.vault.ready
                label:app.t(app.vaultLocked?"vaultUnlock":"vaultCreate")
                enabled:!app.locked
                Layout.topMargin:10
                onInvoked:protection.submit()
            }
            RowOption {
                visible:!!app.vault && app.vault.ready
                enabled:!app.locked && !app.saveFailed
                label:app.t("vaultLock")
                onInvoked:lockConfirm.open()
            }
            Note {visible:page.app.saveFailed;text:page.app.t("vaultWrite")}
            RowOption {visible:app.saveFailed;label:app.t("save");onInvoked:app.storeGroups()}
            Section {text:page.app.t("autoRefresh")}
            Toggle {key:"onLaunch";enabled:!app.opts.manualNetwork && app.groups.some(g=>g.save)}
            RowOption {label:app.t("hours");kind:"number";key:"hours";high:8760}
            RowOption {label:app.t("clear");warning:true;enabled:(app.hasNodes||!!app.activeUrl)&&!app.locked;onInvoked:app.forget()}
        }
        ColumnLayout {
            visible:page.category==="audit"
            spacing:0
            Layout.fillWidth:true
            Section {text:page.app.t("connection")}
            Toggle {key:"manualNetwork";enabled:!app.locked && !app.updating && !app.checkingApp}
            Note {visible:page.app.opts.manualNetwork;text:page.app.t("manualNote");Layout.bottomMargin:12}
            RowOption {label:app.t("inbound");onInvoked:page.category="inbound"}
            Section {text:page.app.t("address")}
            RowOption {
                kind:"select"
                label:app.t("ipPolicy")
                enabled:!app.locked && !app.opts.manualNetwork
                choices:app.ipModes
                index:app.effectivePolicy
                onPicked:function(i){
                    if(i===2 && app.opts.ipPolicy!==2){
                        policyConfirm.open()
                        return
                    }
                    app.setOption("ipPolicy",i)
                }
            }
            Note {visible:page.app.effectivePolicy!==0;text:page.app.t(page.app.opts.ipPolicy===2?"ipConsent":"ipConsentProxy")}
            Section {text:page.app.t("logs")}
            RowOption {label:app.t("audit");onInvoked:app.openPrivacy()}
            RowOption {label:app.t("clearLog");enabled:!app.api.ipBusy && app.events.length>0;onInvoked:app.clearLog()}
            Note {text:page.app.t("auditNote")}
        }
        ColumnLayout {
            visible:page.category==="diagnostics"
            spacing:0
            Layout.fillWidth:true
            Section {text:"TCP / QUIC"}
            Toggle {key:"showLatency"}
            Toggle {key:"autoProbe";enabled:!app.opts.manualNetwork&&app.opts.showLatency&&!app.locked}
            RowOption {label:app.t("timeout");kind:"number";key:"timeout";low:1;high:15}
            RowOption {label:app.t("probe")+"    "+app.ms(app.latency);enabled:app.selected>=0&&!app.locked;onInvoked:app.measure()}
        }
        ColumnLayout {
            visible:page.category==="appUpdates"
            Layout.fillWidth:true
            spacing:0
            Section {text:"lucovisa/UP   /   GitHub Releases"}
            RowOption {kind:"text";label:app.t("appVersion");value:app.buildTag}
            RowOption {label:app.t("days");kind:"number";key:"appDays";high:2147483647}
            RowOption {
                visible:!app.mobile
                label:app.t("install")
                key:"appInstall"
                enabled:app.buildTag!=="&&" && !app.checkingApp && app.api.appUpdateState!=="appReady"
                checked:app.buildTag!=="&&" && app.opts.appInstall
            }
            RowOption {key:"appNotify";label:app.t("notify")}
            RowOption {
                label:app.t(app.api.appUpdateState==="appAvailable"?"apply":"check")
                enabled:!app.locked && !app.checkingApp
                visible:app.api.appUpdateState!=="appReady"
                onInvoked:app.api.checkApp(app.api.appUpdateState==="appAvailable",false)
            }
            RowOption {
                label:app.t("appReleases")
                onInvoked:Qt.openUrlExternally("https://github.com/lucovisa/UP/releases/latest")
            }
            Note {visible:!!page.app.api.appUpdateState;text:page.app.updateMessage}
            Note {visible:page.app.mobile;text:page.app.t("appAndroid")}
        }
        ColumnLayout {
            visible:page.category==="updates"
            Layout.fillWidth:true
            spacing:0
            Section {text:"XTLS/Xray-core   /   GitHub Releases"}
            RowOption {label:app.t("days");kind:"number";key:"days";high:2147483647}
            Toggle {key:"install"}
            Toggle {key:"notify"}
            RowOption {label:app.t(app.api.updateState==="available"?"apply":"check");enabled:!app.updating&&!app.locked;onInvoked:app.api.checkCore(app.api.updateState==="available")}
            Note {visible:!!page.app.api.updateState;text:page.app.t(page.app.api.updateState)}
        }
    }
    Popup {
        id:lockConfirm
        modal:true
        focus:true
        anchors.centerIn:Overlay.overlay
        padding:18
        width:Math.min(450,page.app.width-24)
        background:Rectangle {radius:6;color:page.app.rowBg}
        contentItem:ColumnLayout {
            spacing:16
            Word {text:page.app.t("vaultLockNote");Layout.fillWidth:true;wrapMode:Text.Wrap}
            RowLayout {
                Layout.alignment:Qt.AlignRight
                UpButton {app:page.app;text:app.t("close");onClicked:lockConfirm.close()}
                UpButton {app:page.app;text:app.t("vaultLock");primary:true;onClicked:{app.lockVault();lockConfirm.close()}}
            }
        }
    }
    Popup {
        id:policyConfirm
        modal:true
        focus:true
        anchors.centerIn:Overlay.overlay
        padding:18
        width:Math.min(450,page.app.width-24)
        background:Rectangle {radius:6;color:page.app.rowBg;border.color:page.app.edge}
        contentItem:ColumnLayout {
            spacing:16
            Word {text:page.app.t("ipConsent");Layout.fillWidth:true;wrapMode:Text.Wrap}
            RowLayout {
                Layout.alignment:Qt.AlignRight
                UpButton {app:page.app;text:app.t("close");onClicked:policyConfirm.close()}
                UpButton {app:page.app;text:app.t("enable");primary:true;onClicked:{app.setOption("ipPolicy",2);policyConfirm.close()}}
            }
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
