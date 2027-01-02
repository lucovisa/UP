import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AbstractButton {
    id: button
    required property var app
    implicitWidth: 230
    implicitHeight: 32
    enabled: !app.mobile && !app.locked
    text: app.modeLabel
    onClicked: selector.open()
    background: Rectangle { radius: 4; color: button.app.layer; border.color: button.visualFocus?button.app.accent:button.app.edge }
    contentItem: RowLayout {
        Word { Layout.leftMargin:14; Layout.fillWidth:true; text:button.text; color:button.app.ink }
        Canvas {
            Layout.rightMargin:15
            visible: !button.app.mobile
            rotation:selector.visible?180:0
            Behavior on rotation {enabled:button.app.opts.motion;NumberAnimation {duration:160;easing.type:Easing.OutQuad}}
            implicitWidth:12
            implicitHeight:8
            property color pen:button.app.sub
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
    }
    Popup {
        id: selector
        width: Math.min(button.app.width-24,Math.max(285,button.width))
        x: Math.min(0,button.app.width-button.mapToItem(button.app.contentItem,0,0).x-width-12)
        y: button.mapToItem(button.app.contentItem,0,0).y>implicitHeight+12?-implicitHeight-5:button.height+5
        margins: 8
        padding: 6
        focus: true
        enter:Transition {NumberAnimation {property:"opacity";from:0;to:1;duration:button.app.opts.motion?130:0}}
        exit:Transition {NumberAnimation {property:"opacity";from:1;to:0;duration:button.app.opts.motion?90:0}}
        background: Rectangle {radius:5;color:button.app.side;border.color:button.app.edge}
        contentItem: ColumnLayout {
            spacing: 1
            Repeater {
                model:["proxy","tun","xray","sing","tun2proxy"]
                delegate: AbstractButton {
                    id: opt
                    required property string modelData
                    property bool active: button.app.mode===modelData
                    Layout.fillWidth:true
                    implicitHeight:modelData==="tun"?30:32
                    enabled:modelData!=="tun" && (!button.app.opts.localAuth || modelData==="proxy")
                    text:button.app.modeName(modelData)
                    contentItem:Word {
                        text:opt.text
                        leftPadding:9
                        color:opt.enabled?button.app.ink:button.app.sub
                        font.bold:opt.modelData==="tun"
                    }
                    background:Rectangle {
                        color:opt.active?button.app.tint:(opt.visualFocus||opt.hovered)?button.app.layer:"transparent"
                        Rectangle { visible:opt.active;width:3;height:20;anchors.verticalCenter:parent.verticalCenter;color:button.app.accent }
                        Rectangle {visible:opt.modelData==="tun";height:1;width:parent.width;color:button.app.edge}
                    }
                    onClicked:{button.app.setOption("mode",modelData);selector.close()}
                }
            }
            Word {
                visible:button.app.opts.localAuth
                Layout.fillWidth:true
                wrapMode:Text.Wrap
                color:button.app.sub
                text:button.app.t("authConflict")
            }
            Rectangle {Layout.fillWidth:true;implicitHeight:1;color:button.app.edge}
            AbstractButton {
                id:dns
                Layout.fillWidth:true
                implicitHeight:Math.max(42,contentItem.implicitHeight+12)
                enabled:button.app.mode!=="proxy" && !button.app.locked
                opacity:enabled?1:.52
                text:button.app.t("localDns")
                Accessible.checkable:true
                Accessible.checked:button.app.opts.localDns
                onClicked:button.app.setOption("localDns",!button.app.opts.localDns)
                background:Rectangle {radius:3;color:dns.hovered || dns.visualFocus?button.app.layer:"transparent"}
                contentItem:RowLayout {
                    spacing:10
                    Word {Layout.leftMargin:9;Layout.fillWidth:true;text:dns.text;color:button.app.ink;wrapMode:Text.Wrap}
                    UpSwitch {app:button.app;active:button.app.opts.localDns;Layout.rightMargin:9}
                }
            }
        }
    }
}
