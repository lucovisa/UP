import QtQuick
Item {
    id:mark
    required property var app
    property string title
    readonly property string flag:app.flag(title)
    implicitWidth:23
    implicitHeight:23
    NavIcon {anchors.fill:parent;shape:"servers";pen:mark.app.sub;visible:mark.flag===""}
    Text {
        anchors.centerIn:parent
        visible:!!mark.flag
        text:mark.flag?String.fromCodePoint(mark.flag.charCodeAt(0)+127397,mark.flag.charCodeAt(1)+127397):""
        font.family:"Noto Color Emoji"
        font.pixelSize:Math.round(mark.height*.93)
        renderType:Text.NativeRendering
        color:mark.app.ink
    }
}
