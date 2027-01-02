import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:r
    required property var app
    required property string label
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
            Word {text:r.label;Layout.fillWidth:true;wrapMode:Text.Wrap;color:r.warning?"#eb5056":r.app.ink;font.weight:Font.Normal}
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
            delegate:ItemDelegate {
                id:choice
                required property int index
                required property string modelData
                width:select.width
                implicitHeight:36
                contentItem:Word {text:choice.modelData;color:r.app.ink}
                background:Rectangle {color:choice.index===select.highlightedIndex?r.app.tint:r.app.rowBg}
            }
            onActivated:function(i){r.picked(i);currentIndex=Qt.binding(function(){return r.index})}
            background:Rectangle {radius:3;color:r.app.layer}
            indicator:NavIcon {shape:"next";rotation:90;pen:r.app.sub;width:16;height:16;x:select.width-25;y:8}
            contentItem:Word {text:select.displayText;color:r.app.ink;leftPadding:7;rightPadding:20;font.pixelSize:14}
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
            onValueModified:{r.app.setOption(r.key,value)}
        }
    }
    Component {
        id:toggle
        Row {
            spacing:12
            UpSwitch {app:r.app;active:r.checked}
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
                if(r.key)r.app.setOption(r.key,next)
                r.flipped(next)
            }else r.invoked()
        }
    }
}
