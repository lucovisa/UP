import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:view
    required property var app
    color:app.dark?"#1e1f25":"#eceef5"
    clip:true
    Canvas {
        anchors.fill:parent
        property bool dark:view.app.dark
        onDarkChanged:requestPaint()
        onWidthChanged:requestPaint()
        onHeightChanged:requestPaint()
        onPaint:{
            let c=getContext("2d")
            c.reset()
            c.fillStyle=dark?"#212229":"#e6e9f1"
            c.beginPath()
            c.moveTo(0,0);c.lineTo(width,0);c.lineTo(width,height*.82)
            c.bezierCurveTo(width*.78,height*.55,width*.2,height*.39,0,height*.19)
            c.closePath();c.fill()
            c.fillStyle=dark?"#1b1c21":"#e3e5ee"
            c.beginPath();c.moveTo(0,height*.74);c.lineTo(width*.47,height);c.lineTo(0,height);c.closePath();c.fill()
        }
    }
    ModeMenu {
        id:modes
        app:view.app
        anchors.top:parent.top
        anchors.right:parent.right
        anchors.margins:view.app.gutter
        width:Math.min(285,parent.width-2*view.app.gutter)
    }
    AbstractButton {
        id:power
        anchors.horizontalCenter:parent.horizontalCenter
        y:modes.y+modes.height+12
        width:Math.max(88,Math.min(232,view.width-24,footer.y-y-12))
        height:width
        enabled:!view.app.api.busy && (!view.app.api.ipBusy || view.app.api.connected)
        text:view.app.t(view.app.api.connected?"stop":view.app.selected>=0?"start":view.app.hasNodes?"choose":"add")
        Accessible.name:text
        onClicked:view.app.action()
        scale:down?.96:1
        Behavior on scale {enabled:view.app.opts.motion;NumberAnimation {duration:125;easing.type:Easing.OutCubic}}
        Rectangle {
            id:pulse
            anchors.centerIn:parent
            width:parent.width*.87
            height:width
            radius:width/2
            color:"transparent"
            border.width:1
            border.color:view.app.accent
            opacity:0
            visible:view.app.opts.motion && (view.app.api.busy || view.app.api.connected)
            ParallelAnimation on opacity {
                running:pulse.visible
                loops:Animation.Infinite
                NumberAnimation {from:.75;to:0;duration:view.app.api.busy?940:2600;easing.type:Easing.OutQuad}
            }
            NumberAnimation on scale {
                running:pulse.visible
                from:.96
                to:1.14
                duration:view.app.api.busy?940:2600
                loops:Animation.Infinite
                easing.type:Easing.OutQuad
            }
        }
        background:Canvas {
            property bool night:view.app.dark
            property bool live:view.app.api.connected
            onLiveChanged:requestPaint()
            onNightChanged:requestPaint()
            onWidthChanged:requestPaint()
            onPaint:{
                const c=getContext("2d")
                c.reset()
                c.scale(width/220,height/220)
                function arc(r,a,b,w,col){c.beginPath();c.arc(110,110,r,a,b);c.lineWidth=w;c.strokeStyle=col;c.stroke()}
                arc(108,0,2*Math.PI,1.5,live?"#8074ff":night?"#454462":"#b3b7ce")
                let g=c.createLinearGradient(0,20,0,200)
                g.addColorStop(0,night?"#2b2e3b":"#dce1ef")
                g.addColorStop(1,night?"#393f55":"#c3cadf")
                arc(78,0,2*Math.PI,24,g)
                arc(66,0,2*Math.PI,2,live?"#8b80eb":night?"#4a4e62":"#bdc1d6")
            }
        }
        contentItem:Column {
            spacing:power.width>170?8:3
            topPadding:(power.height-implicitContentHeight)/2
            readonly property int implicitContentHeight:sign.height+(stateLabel.visible?stateLabel.implicitHeight+spacing:0)+(duration.visible?duration.implicitHeight+spacing:0)
            NavIcon {
                id:sign
                width:Math.max(18,power.width*.13)
                height:width
                anchors.horizontalCenter:parent.horizontalCenter
                shape:"power"
                pen:view.app.accent
            }
            Word {
                id:stateLabel
                width:parent.width*.56
                anchors.horizontalCenter:parent.horizontalCenter
                horizontalAlignment:Text.AlignHCenter
                font.pixelSize:14
                visible:power.width>=192 && !view.app.api.busy && implicitWidth<=width
                color:view.app.sub
                text:view.app.t(view.app.api.connected?"online":view.app.api.busy?view.app.api.state:"idle")
            }
            Word {id:duration;visible:view.app.api.connected && power.width>=156;text:view.app.elapsed;anchors.horizontalCenter:parent.horizontalCenter;font.pixelSize:14;color:view.app.ink}
        }
    }
    ColumnLayout {
        id:footer
        width:parent.width-2*view.app.gutter
        anchors.horizontalCenter:parent.horizontalCenter
        anchors.bottom:parent.bottom
        anchors.bottomMargin:view.app.gutter
        spacing:10
        Word {
            Layout.fillWidth:true
            visible:text.length>0 && view.height>=420
            text:view.app.notice
            wrapMode:Text.Wrap
            maximumLineCount:view.height>=480?3:2
            font.pixelSize:14
            horizontalAlignment:Text.AlignHCenter
            color:view.app.sub
        }
        UpButton {
            app:view.app
            visible:app.api.state==="portBusy" && app.attemptedPort===app.opts.port
            text:app.t("changePort")
            Layout.alignment:Qt.AlignHCenter
            onClicked:app.openSettings("inbound")
        }
        ServerMark {app:view.app;visible:view.height>375 && view.app.selected>=0;title:view.app.server;Layout.alignment:Qt.AlignHCenter;Layout.preferredWidth:34;Layout.preferredHeight:34}
        Word {
            Layout.fillWidth:true
            horizontalAlignment:Text.AlignHCenter
            color:view.app.ink
            visible:view.app.selected>=0 || view.app.compact || view.app.tab===0
            text:view.app.selected>=0?view.app.cleanTitle(view.app.server):view.app.t(view.app.hasNodes?"choose":"none")
            font.pixelSize:15
        }
        UpButton {
            app:view.app
            primary:true
            Layout.preferredWidth:Math.min(Math.max(192,implicitWidth),parent.width)
            Layout.alignment:Qt.AlignHCenter
            visible:true
            enabled:!app.api.busy && !app.api.ipBusy
            text:app.api.connected?app.t("probe")+(app.routeDelay===-1?"":"   "+(app.routeDelay===-2?"×":app.ms(app.routeDelay))):app.pendingStart?app.t("checking"):app.selected<0?app.t(app.hasNodes?"choose":app.vaultLocked?"vaultUnlock":app.activeUrl?"refresh":"add"):app.t("probe")+(app.latency!==-1?"   "+app.ms(app.latency):"")
            onClicked:app.selected>=0?app.measure():app.action()
            ToolTip.visible:hovered
            ToolTip.text:app.t(app.api.connected?"onlineProbe":"probeHint")
        }
    }
}
