import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id:panel
    required property var app
    readonly property bool existing:!!app.vault && app.vault.present
    property string problem:""
    signal accepted()
    spacing:8
    Layout.fillWidth:true
    onVisibleChanged:if(!visible)clear()
    function clear(){
        secret.clear()
        repeatSecret.clear()
        problem=""
    }
    function submit(){
        if(!visible || app.locked || !app.vault)return false
        if(!existing && (secret.text.length<12 || secret.text!==repeatSecret.text)){
            problem=app.t("vaultMismatch")
            return false
        }
        const ok=app.openVault(secret.text)
        clear()
        if(!ok)problem=app.t(existing?"vaultInvalid":"vaultWrite")
        return ok
    }
    component Secret:TextField {
        Layout.fillWidth:true
        Layout.minimumWidth:0
        implicitHeight:38
        leftPadding:11
        echoMode:TextInput.Password
        maximumLength:1024
        inputMethodHints:Qt.ImhSensitiveData|Qt.ImhNoPredictiveText|Qt.ImhHiddenText
        color:panel.app.ink
        placeholderTextColor:panel.app.sub
        background:Rectangle {
            color:panel.app.layer
            radius:3
            border.color:parent.activeFocus?panel.app.accent:panel.app.edge
        }
    }
    Word {
        text:panel.app.t(panel.existing?"vaultPrompt":"vaultIntro")
        Layout.fillWidth:true
        wrapMode:Text.Wrap
        color:panel.app.sub
    }
    Secret {
        id:secret
        placeholderText:panel.app.t("vaultPassword")
        onAccepted:panel.existing?panel.accepted():repeatSecret.forceActiveFocus()
    }
    Secret {
        id:repeatSecret
        visible:!panel.existing
        placeholderText:panel.app.t("vaultRepeat")
        onAccepted:panel.accepted()
    }
    Word {visible:!!text;text:panel.problem;Layout.fillWidth:true;wrapMode:Text.Wrap;color:panel.app.ink}
}
