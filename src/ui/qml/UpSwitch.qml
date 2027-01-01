import QtQuick

Rectangle {
    id:track
    required property var app
    required property bool active
    implicitWidth:38
    implicitHeight:22
    radius:11
    color:active?app.accent:app.dark?"#55565f":"#afb2bf"
    Behavior on color {enabled:track.app.opts.motion;ColorAnimation {duration:125}}
    Rectangle {
        width:16
        height:16
        radius:8
        color:"#fafafd"
        y:3
        x:track.active?track.width-width-3:3
        Behavior on x {enabled:track.app.opts.motion;NumberAnimation {duration:145;easing.type:Easing.OutCubic}}
    }
}
