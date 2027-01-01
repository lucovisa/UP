import QtQuick
import QtQuick.Controls
AbstractButton {
    id: control
    required property var app
    property bool primary: false
    property bool quiet: false
    scale:down?.97:1
    Behavior on scale {enabled:control.app.opts.motion;NumberAnimation {duration:100;easing.type:Easing.OutCubic}}
    implicitHeight: 32
    implicitWidth: label.implicitWidth+32
    leftPadding: 10
    rightPadding: 10
    opacity: enabled?1:.48
    contentItem: Word {
        id: label
        text: control.text
        font.weight: Font.Normal
        horizontalAlignment: Text.AlignHCenter
        color: control.primary?control.app.contrastInk:control.app.ink
    }
    background: Rectangle {
        radius: 3
        color: control.primary?control.app.accent:control.down?control.app.tint:control.quiet?"transparent":control.app.layer
        border.color: control.visualFocus?control.app.ink:"transparent"
    }
}
