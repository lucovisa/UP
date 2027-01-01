import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:r
    required property var app
    required property string label
    property string hint:""
    property string value:""
    property string key:""
    property string kind:key?"switch":"link"
    property var choices:[]
    property int index:0
    property int low:0
    property int high:65535
    property bool warning:false
    property bool checked:key?!!app.opts[key]:false
    property bool stacked:width<440 && (kind==="select" || kind==="number" || kind==="text" || kind==="mode")
    signal invoked()
    signal flipped(bool value)
    signal picked(int value)
    Layout.fillWidth:true
    implicitHeight:Math.max(45,body.implicitHeight+12)
    color:app.panel
    opacity:enabled?1:.52
    Rectangle {anchors.bottom:parent.bottom;width:parent.width;height:1;color:r.app.edge}
    GridLayout {
        id:body
        x:14
        width:parent.width-28
        y:(parent.height-height)/2
        height:implicitHeight
        columns:r.stacked?1:2
        columnSpacing:10
        ColumnLayout {
            Layout.fillWidth:true
            Layout.minimumWidth:0
            spacing:4
            Word {text:r.label;Layout.fillWidth:true;wrapMode:Text.Wrap;color:r.warning?"#eb5056":r.app.ink;font.weight:r.hint?Font.DemiBold:Font.Normal}
            Word {visible:!!r.hint;text:r.hint;Layout.fillWidth:true;wrapMode:Text.Wrap;color:r.app.sub;font.pixelSize:13}
        }
        Loader {
            Layout.preferredWidth:r.stacked?body.width:r.kind==="text"?body.width*.49:["select","mode","number"].includes(r.kind)?200:implicitWidth
            Layout.fillWidth:r.stacked
            sourceComponent:r.kind==="select"?selectBox:r.kind==="switch"?toggle:r.kind==="number"?numberBox:r.kind==="mode"?modeBox:r.kind==="text"?detail:arrow
        }
    }
    Component {id:arrow;NavIcon {shape:"next";pen:r.app.sub;implicitWidth:14;implicitHeight:14}}
    Component {id:detail;Word {text:r.value;color:r.app.sub;wrapMode:Text.WrapAnywhere;horizontalAlignment:r.stacked?Text.AlignLeft:Text.AlignRight}}
    Component {id:modeBox;ModeMenu {app:r.app}}
    Component {
        id:selectBox
        ComboBox {
            id:select
            model:r.choices
            currentIndex:r.index
            implicitHeight:32
            onActivated:function(i){r.picked(i)}
            background:Rectangle {radius:3;color:r.app.layer}
            indicator:NavIcon {shape:"next";rotation:90;pen:r.app.sub;width:16;height:16;x:select.width-25;y:8}
            contentItem:Word {text:select.displayText;color:r.app.ink;leftPadding:7;rightPadding:20;font.pixelSize:13}
        }
    }
    Component {
        id:numberBox
        SpinBox {
            editable:true
            from:r.low
            to:r.high
            value:r.app.opts[r.key]
            implicitHeight:34
            textFromValue:function(v,locale){return String(v)}
            onValueModified:{r.app.opts[r.key]=value;r.app.opts.sync()}
        }
    }
    Component {
        id:toggle
        Row {
            spacing:12
            Word {visible:r.width>395;text:r.app.t(r.checked?"on":"off");color:r.app.ink;height:20}
            Rectangle {
                height:20
                width:40
                radius:10
                color:r.checked?r.app.accent:"transparent"
                Behavior on color {enabled:r.app.opts.motion;ColorAnimation {duration:145}}
                border.color:r.checked?r.app.accent:r.app.ink
                Rectangle {
                    width:13;height:13;radius:7;y:3.5;x:r.checked?23:4;color:r.checked?"white":r.app.ink
                    Behavior on x {enabled:r.app.opts.motion;NumberAnimation {duration:155;easing.type:Easing.OutCubic}}
                }
            }
        }
    }
    AbstractButton {
        anchors.fill:parent
        visible:r.kind==="switch" || r.kind==="link"
        Accessible.name:r.label
        Accessible.checkable:r.kind==="switch"
        Accessible.checked:r.checked
        background:Rectangle {color:"transparent";border.color:parent.visualFocus?r.app.accent:"transparent"}
        onClicked:{
            if(r.kind==="switch"){
                let next=!r.checked
                if(r.key){r.app.opts[r.key]=next;r.app.opts.sync()}
                r.flipped(next)
            }else r.invoked()
        }
    }
}
