import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id:page
    required property var app
    property string filter:"main"
    property bool license:false
    property bool summary:false
    readonly property var channels:["main","core","tunnel","subscription"]
    onVisibleChanged:{license=false;summary=false}
    function report(){summary=!summary}
    function formatted(n){
        if(n===undefined)return "—"
        let unit=0
        while(n>=1024 && unit<3){unit++;n/=1024}
        return n.toFixed(1)+" "+["B","KiB","MiB","GiB"][unit]
    }
    function logText(){
        if(summary)return "UP "+Qt.application.version+"\n"+app.device+"\n"+app.modeLabel+"\n"+app.t(app.api.state)+"\n"+app.elapsed+"\n"+app.t("ping")+"   "+(app.ms(app.latency)||"—")
        return app.events.filter(e=>filter==="main"||filter===e.group).map(e=>"["+e.time+"]   ["+app.t(e.group)+"]   "+app.t(e.key)).join("\n")
    }
    component Section:Word {Layout.fillWidth:true;Layout.topMargin:14;Layout.bottomMargin:7;textFormat:Text.PlainText}
    component Info:OptionRow {app:page.app;kind:"text"}
    ColumnLayout {
        anchors.fill:parent
        anchors.margins:page.app.gutter
        spacing:12
        Word {Layout.fillWidth:true;font.pixelSize:23;text:page.app.t(page.app.tab===3?"stats":page.app.tab===4?"logs":"about")}
        ScrollView {
            id:stats
            visible:page.app.tab===3
            Layout.fillWidth:true
            Layout.fillHeight:true
            clip:true
            contentWidth:availableWidth
            ColumnLayout {
                width:stats.availableWidth
                spacing:0
                Section {text:page.app.t("server")}
                Info {label:app.t("startTime");value:app.started?Qt.formatDateTime(new Date(app.started),"hh:mm:ss"):"—"}
                Info {label:app.t("duration");value:app.elapsed}
                Section {text:page.app.t("bandwidth")}
                Info {label:app.t("down");value:app.rates.length?page.formatted(app.rates[0])+"/s":"—"}
                Info {label:app.t("up");value:app.rates.length?page.formatted(app.rates[1])+"/s":"—"}
                Section {text:page.app.t("traffic")}
                Info {label:app.t("down");value:page.formatted(app.totals[0])}
                Info {label:app.t("up");value:page.formatted(app.totals[1])}
                Section {text:page.app.t("direct")}
                Info {label:app.t("down");value:"—"}
                Info {label:app.t("up");value:"—"}
                Word {Layout.topMargin:10;Layout.fillWidth:true;wrapMode:Text.Wrap;color:page.app.sub;text:page.app.t("counterHint")}
            }
        }
        ColumnLayout {
            visible:page.app.tab===4
            Layout.fillWidth:true
            Layout.fillHeight:true
            spacing:10
            RowLayout {
                Word {Layout.fillWidth:true;text:page.app.t("reportHint");wrapMode:Text.Wrap}
                UpButton {app:page.app;text:app.t(page.summary?"logs":"report");onClicked:page.report()}
            }
            GridLayout {
                columns:page.width<620?2:4
                columnSpacing:1
                rowSpacing:1
                Layout.fillWidth:true
                Repeater {
                    model:page.channels
                    delegate:AbstractButton {
                        id:channel
                        required property string modelData
                        Layout.fillWidth:true
                        Layout.preferredWidth:1
                        Layout.minimumWidth:0
                        implicitHeight:34
                        onClicked:{page.summary=false;page.filter=modelData}
                        contentItem:Word {text:page.app.t(channel.modelData);horizontalAlignment:Text.AlignHCenter;font.pixelSize:13}
                        background:Rectangle {
                            color:page.filter===channel.modelData?page.app.bg:page.app.rowBg
                            border.color:page.app.edge
                            Rectangle {visible:page.filter===channel.modelData;anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;width:20;height:3;color:page.app.accent}
                        }
                    }
                }
            }
            ScrollView {
                Layout.fillWidth:true
                Layout.fillHeight:true
                clip:true
                TextArea {
                    text:page.logText()
                    textFormat:TextEdit.PlainText
                    readOnly:true
                    selectByMouse:true
                    wrapMode:TextEdit.WrapAnywhere
                    color:page.app.ink
                    background:Rectangle {color:page.app.side}
                }
            }
        }
        ScrollView {
            id:about
            visible:page.app.tab===5&&!page.license
            Layout.fillWidth:true
            Layout.fillHeight:true
            clip:true
            contentWidth:availableWidth
            ColumnLayout {
                width:about.availableWidth
                spacing:0
                Info {label:app.t("appVersion");value:Qt.application.version;color:app.layer}
                Info {label:app.t("coreVersion");value:app.versions.xray||"—"}
                Info {label:app.t("tunVersion");visible:!app.mobile;value:"Sing-box  "+(app.versions["sing-box"]||"—")+"    tun2proxy  "+(app.versions["tun2proxy-bin"]||"—");color:app.layer}
                Info {label:app.t("device");value:app.device}
                Info {label:app.t("kernel");value:app.kernelInfo;color:app.layer}
                Info {label:app.t("arch");value:app.architecture}
                Info {label:app.t("mode");value:app.modeLabel;color:app.layer}
                OptionRow {app:page.app;label:app.t("audit");onInvoked:app.openSettings("audit")}
                OptionRow {app:page.app;label:app.t("licenses");onInvoked:page.license=true}
                Word {Layout.fillWidth:true;Layout.topMargin:12;wrapMode:Text.Wrap;text:page.app.t("privacy");color:page.app.sub}
            }
        }
        UpButton {app:page.app;visible:app.tab===5&&page.license;text:app.t("close");onClicked:page.license=false}
        ScrollView {
            visible:page.app.tab===5 && page.license
            Layout.fillWidth:true
            Layout.fillHeight:true
            clip:true
            TextArea {
                text:"Xray-core   /   XTLS\nhttps://github.com/XTLS/Xray-core/releases\n\n"+page.app.licenseText
                textFormat:TextEdit.PlainText
                readOnly:true
                selectByMouse:true
                wrapMode:TextEdit.Wrap
                color:page.app.ink
                background:Rectangle {color:page.app.side}
            }
        }
    }
}
