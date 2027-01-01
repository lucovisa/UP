import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:sheet
    required property var app
    property bool conceal:false
    property bool save:false
    property bool masked:true
    readonly property bool single:/^(ss|trojan|vmess|vless):\/\//i.test(address.text.trim())
    ParallelAnimation {
        id:appear
        NumberAnimation {target:sheet;property:"opacity";from:0;to:1;duration:140}
        NumberAnimation {target:box;property:"scale";from:.975;to:1;duration:190;easing.type:Easing.OutCubic}
    }
    function begin(){
        titleField.text=app.name
        address.text=app.activeUrl
        save=!!app.prefs.subscriptionUrl
        conceal=app.hideDetails
        masked=true
        scroll.contentItem.contentY=0
        visible=true
        if(app.opts.motion)appear.restart()
        titleField.forceActiveFocus()
    }
    function dismiss(){
        appear.stop();opacity=1;box.scale=1
        visible=false
        titleField.clear()
        address.clear()
        sheet.focus=false
    }
    function submit(){
        if(!app.locked && address.text.trim())app.fetch(address.text,save,titleField.text,conceal,true)
    }
    color:"#99000000"
    MouseArea {anchors.fill:parent;onClicked:sheet.dismiss()}
    component Field: TextField {
        id:field
        Layout.fillWidth:true
        Layout.minimumWidth:0
        implicitHeight:33
        selectByMouse:true
        leftPadding:12
        color:sheet.app.ink
        background:Rectangle {
            color:sheet.app.layer
            radius:3
            Rectangle {anchors.bottom:parent.bottom;width:parent.width;height:field.activeFocus?2:1;color:field.activeFocus?sheet.app.accent:sheet.app.sub}
        }
    }
    Rectangle {
        id:box
        anchors.centerIn:parent
        width:Math.min(770,parent.width)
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
                spacing:8
                RowLayout {
                    Layout.fillWidth:true
                    Word {Layout.fillWidth:true;font.bold:true;font.pixelSize:21;wrapMode:Text.Wrap;text:sheet.app.t("configuration")}
                    AbstractButton {
                        implicitWidth:30
                        implicitHeight:30
                        Accessible.name:sheet.app.t("close")
                        onClicked:sheet.dismiss()
                        NavIcon {anchors.centerIn:parent;shape:"close";pen:sheet.app.sub}
                    }
                }
                Word {text:sheet.app.t("type");color:sheet.app.sub;Layout.topMargin:10}
                Rectangle {
                    Layout.fillWidth:true
                    implicitHeight:32
                    radius:3
                    color:sheet.app.layer
                    Word {anchors.fill:parent;leftPadding:12;text:sheet.single?sheet.app.t("server"):sheet.app.t("subscription")+"  ·  HTTPS";color:sheet.app.ink}
                }
                Word {text:sheet.app.t("subName");color:sheet.app.sub}
                Field {id:titleField;maximumLength:80;onAccepted:address.forceActiveFocus()}
                Word {text:sheet.app.t("subUrl");color:sheet.app.sub}
                Field {
                    id:address
                    maximumLength:16384
                    echoMode:sheet.masked?TextInput.Password:TextInput.Normal
                    inputMethodHints:Qt.ImhSensitiveData|Qt.ImhNoPredictiveText
                    onAccepted:sheet.submit()
                }
                ColumnLayout {
                    spacing:0
                    Layout.fillWidth:true
                    OptionRow {app:sheet.app;color:app.rowBg;label:app.t("hideDetails");kind:"switch";checked:sheet.conceal;onFlipped:function(v){sheet.conceal=v}}
                    OptionRow {app:sheet.app;color:app.rowBg;label:app.t("mask");kind:"switch";checked:sheet.masked;onFlipped:function(v){sheet.masked=v}}
                    OptionRow {visible:!sheet.single;app:sheet.app;color:app.rowBg;label:app.t("remember");kind:"switch";checked:sheet.save;onFlipped:function(v){sheet.save=v}}
                }
                Word {Layout.fillWidth:true;wrapMode:Text.Wrap;visible:!!text;text:["badUrl","empty","networkError","loading","failed"].includes(sheet.app.api.state)?sheet.app.notice:"";color:sheet.app.ink}
                UpButton {
                    app:sheet.app
                    Layout.topMargin:16
                    Layout.alignment:Qt.AlignRight
                    primary:true
                    text:app.t(app.activeUrl?"save":"submit")
                    enabled:!!address.text.trim()&&!app.locked
                    onClicked:sheet.submit()
                }
            }
        }
    }
}
