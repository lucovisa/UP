import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:rail
    required property var app
    color:app.dark?"#202020":"#ececee"
    width:app.mobile?46:68
    component Tool:AbstractButton {
        id:btn
        required property string navKey
        property int page: -1
        property bool current:page===rail.app.tab
        Layout.fillWidth:true
        implicitHeight:Math.min(44,(rail.height-10)/7)
        text:rail.app.t(navKey)
        Accessible.name:text
        ToolTip.text:text
        ToolTip.delay:420
        ToolTip.visible:hovered && !rail.app.mobile
        enabled:navKey!=="add"||!rail.app.locked
        opacity:enabled?1:.4
        onClicked:{
            if(navKey==="add")rail.app.openLink()
            else if(navKey==="settings")rail.app.openSettings("root")
            else rail.app.tab=page
        }
        background:Rectangle {
            radius:3
            color:btn.current?(rail.app.dark?"#070707":"#fafafa"):btn.hovered?rail.app.side:"transparent"
            border.color:btn.visualFocus?rail.app.accent:"transparent"
            Rectangle {visible:btn.current;anchors.verticalCenter:parent.verticalCenter;width:3;height:16;radius:1.5;color:rail.app.accent}
        }
        contentItem:Item {NavIcon {anchors.centerIn:parent;shape:btn.navKey;pen:rail.app.ink}}
    }
    ColumnLayout {
        anchors.fill:parent
        anchors.margins:4
        spacing:0
        Tool {navKey:"home";page:0}
        Tool {navKey:"add"}
        Tool {navKey:"servers";page:1}
        Tool {navKey:"settings";page:2}
        Tool {navKey:"stats";page:3}
        Tool {navKey:"logs";page:4}
        Item {Layout.fillHeight:true}
        Tool {navKey:"about";page:5}
    }
}
