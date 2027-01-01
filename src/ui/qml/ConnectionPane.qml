import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: view
    required property var app
    clip:true
    contentWidth:availableWidth
    contentHeight:body.implicitHeight+24
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ColumnLayout {
        id:body
        width:view.availableWidth
        spacing:0
        Terrain {
            app:view.app
            visible:app.opts.landscape
            Layout.fillWidth:true
            Layout.preferredHeight:Math.max(112,Math.min(view.height*.31,view.width*.43))
        }
        ColumnLayout {
            Layout.fillWidth:true
            Layout.leftMargin:view.app.gutter
            Layout.rightMargin:view.app.gutter
            Layout.topMargin:24
            spacing:13
            RowLayout {
                Layout.fillWidth:true
                spacing:10
                Rectangle {implicitWidth:10;implicitHeight:10;radius:5;color:view.app.api.connected?view.app.accent:view.app.api.state==="idle"?view.app.sub:"#dc9445"}
                Word {
                    Layout.fillWidth:true
                    text:view.app.t(view.app.api.state)
                    font.weight:Font.Medium
                    color:view.app.sub
                    wrapMode:Text.Wrap
                }
                Word {visible:view.app.api.connected;text:view.app.elapsed;font.family:"monospace";color:view.app.accent}
            }
            Word {
                Layout.fillWidth:true
                text:view.app.selected>=0?view.app.server:view.app.t(view.app.hasNodes?"choose":"none")
                font.pixelSize:view.width<400?23:28
                font.weight:Font.DemiBold
                font.letterSpacing:-.6
                maximumLineCount:2
                wrapMode:Text.Wrap
            }
            RowLayout {
                Layout.fillWidth:true
                Word { Layout.fillWidth:true;color:view.app.sub;text:(view.app.opts.showProtocol && view.app.scheme?view.app.scheme+"    /    ":"")+"127.0.0.1:"+view.app.opts.port }
                Word { visible:view.app.latency!==-1 && view.app.opts.showLatency; text:view.app.ms(view.app.latency);color:view.app.sub }
            }
            RowLayout {
                Layout.topMargin:5
                Layout.fillWidth:true
                UpButton {
                    app:view.app
                    Layout.fillWidth:true
                    Layout.minimumWidth:0
                    Layout.preferredHeight:50
                    text:app.api.connected?app.t("stop"):app.selected<0?app.t(app.hasNodes?"choose":app.activeUrl?"refresh":"add"):!app.ready?app.t("components"):app.t("start")
                    primary:true
                    enabled:!app.api.busy
                    onClicked:app.action()
                }
                UpButton {
                    app:view.app
                    visible:app.selected>=0 && app.opts.showLatency
                    Layout.preferredWidth:62
                    Layout.preferredHeight:50
                    text:"TCP"
                    Accessible.name:app.t("probe")
                    ToolTip.visible:hovered
                    ToolTip.text:app.t("probe")
                    onClicked:app.measure()
                }
            }
            Rectangle { Layout.fillWidth:true;implicitHeight:1;color:view.app.edge;Layout.topMargin:8 }
            Word {text:view.app.t("mode");color:view.app.sub;Layout.topMargin:4}
            ModeMenu {app:view.app;Layout.fillWidth:true}
            Word { Layout.fillWidth:true;wrapMode:Text.Wrap;color:view.app.sub;font.pixelSize:13;text:view.app.t(view.app.mode==="proxy"?"scope":"tunNote") }
            UpButton {
                app:view.app
                visible:app.opts.notify && ["available","updated"].includes(app.api.updateState)
                text:app.t(app.api.updateState)
                Layout.fillWidth:true
                onClicked:app.openSettings("updates")
            }
        }
    }
}
