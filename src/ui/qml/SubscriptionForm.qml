import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Rectangle {
    id:sheet
    required property var app
    property bool conceal:false
    property bool save:false
    property bool masked:true
    Connections {
        target:sheet.app
        function onActiveChanged(){
            if(!sheet.app.active)sheet.masked=true
        }
    }
    property bool submitted:false
    property string qrHost:""
    property string problem:""
    property bool editing:false
    readonly property var kinds:["subscription","configs","json","qr","server"]
    readonly property string kind:kinds[types.currentIndex]||"subscription"
    readonly property bool manual:kind==="server"
    readonly property bool qr:kind==="qr"
    readonly property bool multiline:kind==="configs" || kind==="json"
    readonly property bool remote:kind==="subscription" && !!address.text && !!app.api.subscriptionHost(address.text)
    readonly property var protocols:["vless","trojan","vmess","ss","hy2"]
    readonly property string protocol:protocols[protocolBox.currentIndex]||"vless"
    readonly property bool usable:manual?!!host.text.trim() && !!secret.text && port.acceptableInput:
                                  multiline?!!editor.text.trim():!!address.text.trim()
    color:"#99000000"

    ParallelAnimation {
        id:appear
        NumberAnimation {target:sheet;property:"opacity";from:0;to:1;duration:140}
        NumberAnimation {target:box;property:"scale";from:.975;to:1;duration:190;easing.type:Easing.OutCubic}
    }
    function clearInputs(){
        qrHost=""
        address.clear()
        secret.clear()
        titleField.clear()
        editor.clear()
        host.clear()
        sni.clear()
        port.text="443"
        save=false
        masked=true
        problem=""
        submitted=false
    }
    function begin(edit){
        clearInputs()
        editing=!!edit
        types.currentIndex=0
        protocolBox.currentIndex=0
        cipher.currentIndex=0
        if(editing){
            address.text=app.activeUrl
            titleField.text=app.name
            save=!!(app.source(app.activeId)||{}).save
        }
        conceal=editing && app.feedHidden
        scroll.contentItem.contentY=0
        visible=true
        if(app.opts.motion)appear.restart()
        address.forceActiveFocus()
    }
    function dismiss(){
        appear.stop()
        opacity=1
        box.scale=1
        visible=false
        clearInputs()
        sheet.focus=false
    }
    function scan(file){
        qrHost=""
        address.clear()
        submitted=false
        const data=app.api.readQr(file)
        if(!data){
            problem=app.t("badQr")
            return
        }
        problem=""
        if(app.api.subscriptionHost(data)){
            qrHost=app.api.subscriptionHost(data)
            if(!qrHost){
                problem=app.t("badUrl")
                return
            }
            types.currentIndex=0
            address.text=data
            save=false
        }else if(data.indexOf("\n")>=0 || data.startsWith("{") || data.startsWith("[")){
            types.currentIndex=data.startsWith("{") || data.startsWith("[")?2:1
            editor.text=data
        }else address.text=data
    }
    function submit(){
        if(!usable || app.locked)return
        let data=multiline?editor.text:address.text
        if(manual){
            data=app.api.serverLink({protocol:protocol,host:host.text,port:port.text,secret:secret.text,
                                      cipher:cipher.currentText,sni:sni.text,name:titleField.text})
            if(!data){problem=app.t("badInput");return}
        }
        if(kind==="subscription" && !remote && data.includes("://") &&
                !/^<?(ss|shadowsocks|trojan|vmess|vless|hy2|hysteria2|vpn):\/\//i.test(data.trim())){
            problem=app.t("badUrl")
            return
        }
        submitted=true
        problem=""
        app.fetch(data,remote && save,titleField.text,conceal,true,remote?"subscription":kind==="json"?"json":"configs",editing?app.activeId:"")
    }
    MouseArea {anchors.fill:parent;onClicked:if(!sheet.app.api.busy)sheet.dismiss()}
    FileDialog {
        id:picker
        title:sheet.app.t("selectQr")
        nameFilters:["PNG, JPEG (*.png *.jpg *.jpeg *.PNG *.JPG *.JPEG)"]
        options:sheet.app.mobile?0:FileDialog.DontUseNativeDialog
        onAccepted:sheet.scan(selectedFile)
    }
    component Field: TextField {
        id:field
        Layout.fillWidth:true
        Layout.minimumWidth:0
        implicitHeight:36
        selectByMouse:true
        leftPadding:11
        rightPadding:11
        color:sheet.app.ink
        placeholderTextColor:sheet.app.sub
        inputMethodHints:Qt.ImhSensitiveData|Qt.ImhNoPredictiveText
        background:Rectangle {
            color:sheet.app.layer
            radius:3
            Rectangle {anchors.bottom:parent.bottom;width:parent.width;height:field.activeFocus?2:1;color:field.activeFocus?sheet.app.accent:sheet.app.sub}
        }
    }
    component Select:ComboBox {
        id:control
        Layout.fillWidth:true
        Layout.minimumWidth:0
        implicitHeight:36
        leftPadding:12
        rightPadding:30
        background:Rectangle {radius:3;color:sheet.app.layer;border.color:control.visualFocus?sheet.app.accent:"transparent"}
        indicator:NavIcon {shape:"next";rotation:control.popup.visible?-90:90;pen:sheet.app.sub;width:16;height:16;x:control.width-25;y:10}
        contentItem:Word {text:control.displayText;color:sheet.app.ink}
        delegate:ItemDelegate {
            id:item
            required property string modelData
            required property int index
            width:control.width
            implicitHeight:36
            leftPadding:12
            contentItem:Word {text:item.modelData;color:sheet.app.ink}
            background:Rectangle {
                color:item.index===control.highlightedIndex?sheet.app.tint:sheet.app.panel
                Rectangle {visible:item.index===control.currentIndex;width:3;height:20;anchors.verticalCenter:parent.verticalCenter;color:sheet.app.accent}
            }
        }
        popup:Popup {
            y:control.height+4
            width:control.width
            padding:3
            implicitHeight:Math.min(190,contentItem.implicitHeight+6)
            margins:6
            background:Rectangle {color:sheet.app.panel;radius:4;border.color:sheet.app.edge}
            contentItem:ListView {
                clip:true
                implicitHeight:contentHeight
                model:control.popup.visible?control.delegateModel:null
                currentIndex:control.highlightedIndex
                ScrollIndicator.vertical:ScrollIndicator {}
            }
        }
    }
    component Caption:Word {Layout.fillWidth:true;color:sheet.app.sub;wrapMode:Text.Wrap}
    Rectangle {
        id:box
        anchors.centerIn:parent
        width:Math.min(752,parent.width)
        height:Math.min(content.implicitHeight+2*sheet.app.gutter+6,parent.height)
        color:sheet.app.rowBg
        MouseArea {anchors.fill:parent}
        ScrollView {
            id:scroll
            anchors.fill:parent
            anchors.margins:sheet.app.gutter
            contentWidth:availableWidth
            contentHeight:content.implicitHeight+4
            clip:true
            ColumnLayout {
                id:content
                width:scroll.availableWidth
                spacing:9
                RowLayout {
                    Layout.fillWidth:true
                    Word {Layout.fillWidth:true;font.bold:true;font.pixelSize:21;wrapMode:Text.Wrap;text:sheet.app.t(sheet.editing?"edit":"configuration")}
                    AbstractButton {
                        implicitWidth:30
                        implicitHeight:30
                        enabled:!sheet.app.api.busy
                        Accessible.name:sheet.app.t("close")
                        onClicked:sheet.dismiss()
                        NavIcon {anchors.centerIn:parent;shape:"close";pen:sheet.app.sub}
                    }
                }
                Caption {text:sheet.app.t("type");Layout.topMargin:6}
                Select {
                    id:types
                    model:sheet.kinds.map(k=>sheet.app.t(k))
                    enabled:!sheet.app.api.busy
                    onActivated:{
                        sheet.clearInputs()
                        sheet.editing=false
                        if(sheet.multiline)editor.forceActiveFocus()
                        else if(sheet.manual)host.forceActiveFocus()
                        else if(!sheet.qr)address.forceActiveFocus()
                    }
                }
                ColumnLayout {
                    visible:sheet.kind==="subscription" || sheet.manual
                    Layout.fillWidth:true
                    spacing:7
                    Caption {text:sheet.app.t(sheet.manual?"serverName":"subName")}
                    Field {id:titleField;maximumLength:80;onAccepted:sheet.manual?host.forceActiveFocus():address.forceActiveFocus()}
                }
                ColumnLayout {
                    Layout.fillWidth:true
                    visible:sheet.manual
                    spacing:8
                    Select {id:protocolBox;model:["VLESS","Trojan","VMess","Shadowsocks","Hysteria 2"];onActivated:secret.clear()}
                    RowLayout {
                        Field {id:host;maximumLength:253;placeholderText:sheet.app.t("host")}
                        Field {id:port;Layout.fillWidth:false;Layout.preferredWidth:78;maximumLength:5;validator:IntValidator {bottom:1;top:65535}
                        inputMethodHints:Qt.ImhDigitsOnly}
                    }
                    Select {id:cipher;visible:sheet.protocol==="ss";model:["aes-128-gcm","aes-256-gcm","chacha20-ietf-poly1305"]}
                    Field {id:sni;visible:sheet.protocol!=="ss";maximumLength:253;placeholderText:"TLS   /   SNI"}
                    Field {
                        id:secret
                        maximumLength:4096
                        placeholderText:sheet.protocol==="vless" || sheet.protocol==="vmess"?"UUID":sheet.app.t("password")
                        echoMode:sheet.masked?TextInput.Password:TextInput.Normal
                        onAccepted:sheet.submit()
                    }
                }
                UpButton {
                    app:sheet.app
                    Layout.fillWidth:true
                    implicitHeight:44
                    visible:sheet.qr
                    text:app.t("selectQr")
                    onClicked:picker.open()
                }
                Caption {visible:sheet.kind==="subscription";text:sheet.app.t("subUrl")}
                Field {
                    id:address
                    visible:sheet.kind==="subscription" || (sheet.qr && !!text)
                    readOnly:sheet.qr
                    onTextEdited:sheet.qrHost=""
                    maximumLength:524288
                    echoMode:sheet.masked?TextInput.Password:TextInput.Normal
                    onAccepted:sheet.submit()
                }
                Caption {
                    visible:sheet.remote && (!!sheet.qrHost || !/^https:/i.test(address.text))
                    text:sheet.app.t("qrTarget")+"  "+sheet.app.api.subscriptionHost(address.text)
                    wrapMode:Text.WrapAnywhere
                }
                Caption {visible:sheet.multiline;text:sheet.app.t(sheet.kind==="json"?"json":"lines")}
                ScrollView {
                    id:editorBox
                    visible:sheet.multiline
                    Layout.fillWidth:true
                    Layout.preferredHeight:Math.min(298,Math.max(125,sheet.height-335))
                    clip:true
                    TextArea {
                        id:editor
                        padding:12
                        selectByMouse:true
                        textFormat:TextEdit.PlainText
                        inputMethodHints:Qt.ImhSensitiveData|Qt.ImhNoPredictiveText
                        color:sheet.app.ink
                        wrapMode:TextEdit.WrapAnywhere
                        placeholderTextColor:sheet.app.sub
                        placeholderText:sheet.kind==="json"?"{  }":"vless://…\ntrojan://…\nss://…\nhy2://…\nvpn://…"
                        background:Rectangle {color:sheet.app.bg;border.color:editor.activeFocus?sheet.app.accent:sheet.app.edge;radius:4}
                    }
                }
                ColumnLayout {
                    spacing:0
                    Layout.fillWidth:true
                    OptionRow {app:sheet.app;color:app.rowBg;label:app.t("hideDetails");kind:"switch";checked:sheet.conceal;onFlipped:function(v){sheet.conceal=v}}
                    OptionRow {visible:!sheet.multiline;app:sheet.app;color:app.rowBg;label:app.t(sheet.manual?"maskSecret":"mask");kind:"switch";checked:sheet.masked;onFlipped:function(v){sheet.masked=v}}
                    OptionRow {visible:sheet.remote;app:sheet.app;color:app.rowBg;label:app.t("remember");kind:"switch";checked:sheet.save;onFlipped:function(v){sheet.save=v}}
                }
                Word {
                    Layout.fillWidth:true
                    wrapMode:Text.Wrap
                    visible:!!text
                    text:sheet.problem || (sheet.submitted && !["idle","online"].includes(sheet.app.api.state)?sheet.app.t(sheet.app.api.state):"")
                    color:sheet.app.ink
                }
                UpButton {
                    app:sheet.app
                    Layout.topMargin:10
                    Layout.alignment:Qt.AlignRight
                    primary:true
                    text:app.t(sheet.editing && sheet.remote?"save":"submit")
                    enabled:sheet.usable && !app.locked
                    onClicked:sheet.submit()
                }
            }
        }
    }
}
