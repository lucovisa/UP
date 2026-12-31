import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: win
    property bool mobile: false
    width: mobile ? 390 : 1120
    height: mobile ? 790 : 720
    minimumWidth: mobile ? 280 : 640
    minimumHeight: mobile ? 320 : 440
    visible: true
    title: "UP"
    font.pixelSize: 14
    Settings {
        id: prefs
        location: configFile
        category: "Appearance"
        property string language: "auto"
        property string theme: "auto"
        property string subscriptionUrl: ""
    }
    Settings {
        id: options
        location: configFile
        category: "Proxy"
        property int port: 10808
        property int days: 1
        property bool install: true
        property bool notify: true
        property double lastCheck: 0
        property double lastAttempt: 0
    }
    readonly property bool compact: mobile || width < 800
    readonly property bool dark: prefs.theme==="light" ? false : prefs.theme==="dark" || platformHints.colorScheme!==Qt.ColorScheme.Light
    readonly property string localeCode: prefs.language==="auto" ? systemLanguageName.split("_")[0].toLowerCase() : prefs.language
    readonly property var dict: translations[localeCode] || translations.en
    function t(key){ return dict[key] || translations.en[key] || key }
    readonly property color bg: dark ? "#10111b" : "#f4f5fd"
    readonly property color side: dark ? "#181924" : "#ffffff"
    readonly property color layer: dark ? "#222432" : "#eef0f8"
    readonly property color edge: dark ? "#303241" : "#dce0ef"
    readonly property color ink: dark ? "#f5f5ff" : "#171a32"
    readonly property color sub: dark ? "#adb0c8" : "#555c78"
    readonly property color accent: upApp.connected ? (dark?"#55e7bd":"#047257") : (dark?"#b2a1ff":"#5941c8")
    readonly property color tint: dark ? "#322e51" : "#eeeaff"
    readonly property bool locked: upApp.connected || upApp.busy
    property int tab: 0
    property int selected: -1
    property string server: ""
    property string scheme: ""
    property string activeUrl: prefs.subscriptionUrl
    property string pending: ""
    property bool remember: false
    property int seconds: 0
    property bool editingLink: false
    color: bg
    palette.window: side
    palette.windowText: ink
    palette.text: ink
    palette.buttonText: ink
    palette.button: layer
    palette.base: layer
    palette.placeholderText: sub
    palette.highlight: "#644ed4"
    palette.highlightedText: "white"
    function openLink(){
        entry.text=activeUrl
        keep.checked=prefs.subscriptionUrl.length>0
        editingLink=true
        modal.open()
        entry.forceActiveFocus()
    }
    function fetch(url,save){
        pending=url.trim()
        remember=save
        upApp.fetchSubscription(pending)
    }
    function action(){
        if(upApp.connected) upApp.disconnectCore()
        else if(selected>=0) upApp.startServer(selected,options.port)
        else if(!list.count) openLink()
        else {tab=1; search.forceActiveFocus()}
    }
    function schedule(){
        const now=Date.now()
        if(!mobile && options.days>0 && upApp.updateState!=="checking" &&
           (options.lastCheck>now || now-options.lastCheck>=86400000*options.days) &&
           (options.lastAttempt>now || now-options.lastAttempt>=3600000)){
            options.lastAttempt=now
            options.sync()
            upApp.checkCore(options.install)
        }
    }
    Timer { interval: 60000; running: !win.mobile; repeat: true; triggeredOnStart: true; onTriggered: win.schedule() }
    Timer { interval: 1000; running: upApp.connected; repeat: true; onTriggered: win.seconds++ }
    property string previous: ""
    Connections {
        target: upApp
        function onChanged(){
            if(!upApp.connected) win.seconds=0
            if(win.previous===upApp.updateState) return
            win.previous=upApp.updateState
            if(["available","updated","current"].includes(win.previous)){
                options.lastCheck=Date.now()
                options.sync()
            }
        }
        function onLoaded(){
            win.activeUrl=win.pending
            prefs.subscriptionUrl=win.remember?win.pending:""
            prefs.sync()
            entry.clear()
            modal.close()
            search.clear()
            win.selected=-1
            win.server=""
            win.scheme=""
            win.tab=1
        }
    }
    component Caption: Label {
        color: win.ink
        textFormat: Text.PlainText
        elide: Text.ElideRight
        Layout.minimumWidth: 0
    }
    component Glyph: Canvas {
        property string kind
        property color stroke: win.sub
        implicitWidth: 22
        implicitHeight: 22
        onStrokeChanged: requestPaint()
        onKindChanged: requestPaint()
        onPaint: {
            let c=getContext("2d")
            c.reset()
            c.scale(width/24,height/24)
            c.strokeStyle=stroke
            c.lineWidth=1.75
            c.lineCap="round"
            c.lineJoin="round"
            function line(a){c.beginPath();c.moveTo(a[0],a[1]);for(let i=2;i<a.length;i+=2)c.lineTo(a[i],a[i+1]);c.stroke()}
            function arc(x,y,r,a=0,b=6.284){c.beginPath();c.arc(x,y,r,a,b);c.stroke()}
            if(kind==="home"){line([3,12,21,12]);line([14,5,21,12,14,19])}
            if(kind==="servers"){arc(12,12,9);line([3,12,21,12]);c.beginPath();c.moveTo(12,3);c.bezierCurveTo(3,14,12,21,12,21);c.bezierCurveTo(18,15,16,7,12,3);c.stroke()}
            if(kind==="settings"){line([3,7,7,7]);arc(10,7,3);line([13,7,21,7]);line([3,17,12,17]);arc(15,17,3);line([18,17,21,17])}
            if(kind==="add"){line([4,12,20,12]);line([12,4,12,20])}
            if(kind==="refresh"){arc(12,12,8,-.4,4.87);line([13,1,16,5,11,8])}
            if(kind==="search"){arc(10,10,7);line([15,15,21,21])}
            if(kind==="power"){c.lineWidth=2.1;arc(12,13,8,-.94,4.08);line([12,2,12,12])}
            if(kind==="node"){c.strokeRect(3,4,18,6);c.strokeRect(3,14,18,6);line([7,7,8,7]);line([7,17,8,17])}
            if(kind==="check")line([4,12,10,18,20,6])
            if(kind==="close"){line([5,5,19,19]);line([19,5,5,19])}
        }
    }
    component IconKey: AbstractButton {
        id: key
        property string kind
        property bool chosen: false
        implicitWidth: 42
        implicitHeight: 42
        hoverEnabled: true
        opacity: enabled?1:0.45
        Accessible.name: text
        ToolTip.visible: hovered && !win.mobile
        ToolTip.text: text
        ToolTip.delay: 450
        background: Rectangle { radius: 12; color: key.chosen?win.tint:key.hovered?win.layer:"transparent"; border.color: key.visualFocus?win.accent:"transparent" }
        contentItem: Item { Glyph { anchors.centerIn: parent; kind: key.kind; stroke: key.chosen?win.accent:win.sub } }
    }
    component Action: AbstractButton {
        id: act
        property bool primary: false
        implicitHeight: Math.max(44,contentItem.implicitHeight+20)
        implicitWidth: contentItem.implicitWidth+34
        hoverEnabled: true
        opacity: enabled?1:0.55
        background: Rectangle {
            radius: 12
            color: act.primary?(act.hovered?"#8067fa":"#6950db"):(act.hovered?win.tint:win.layer)
            border.color: act.visualFocus?win.accent:"transparent"
        }
        contentItem: Caption { text: act.text; font.weight: Font.DemiBold; color: act.primary?"white":win.ink; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
    }
    component Field: TextField {
        id: field
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        implicitHeight: 46
        leftPadding: 14
        rightPadding: 12
        selectByMouse: true
        color: win.ink
        placeholderTextColor: win.sub
        background: Rectangle { radius: 12; color: win.layer; border.color: field.activeFocus?win.accent:win.edge }
    }
    Rectangle {
        id: screen
        anchors.fill: parent
        color: win.bg
        Rectangle {
            id: nav
            width: win.compact?parent.width:72
            height: win.compact?64:parent.height
            anchors.bottom: parent.bottom
            color: win.dark?"#101019":"#f8f9ff"
            GridLayout {
                anchors.fill: parent
                anchors.margins: 10
                columns: win.compact?3:1
                rowSpacing: 12
                Image { visible: !win.compact; source: "qrc:/up.png"; Layout.preferredWidth: 44; Layout.preferredHeight: 44; Layout.alignment: Qt.AlignHCenter; Layout.bottomMargin: 20; Layout.topMargin: 8 }
                Repeater {
                    model: ["home","servers","settings"]
                    IconKey {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        text: win.t(modelData)
                        kind: modelData
                        chosen: win.tab===index
                        onClicked: {
                            win.tab=index
                            if(index===1) search.forceActiveFocus()
                        }
                    }
                }
                Item { visible: !win.compact; Layout.fillHeight: true }
            }
        }
        Item {
            id: body
            x: win.compact?0:nav.width
            width: parent.width-x
            height: parent.height-(win.compact?nav.height:0)
            Rectangle {
                id: sidebar
                width: win.compact?parent.width:Math.min(450,parent.width*.43)
                height: parent.height
                visible: win.tab!==2 && (!win.compact || win.tab===1)
                color: win.side
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 14
                    RowLayout {
                        Layout.fillWidth: true
                        Caption { text: win.t("servers"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true }
                        IconKey {kind:"refresh";text:win.t("refresh");visible:!!win.activeUrl;enabled:!win.locked;onClicked:win.fetch(win.activeUrl,!!prefs.subscriptionUrl)}
                        IconKey {kind:"add";chosen:true;text:win.t("add");enabled:!win.locked;onClicked:win.openLink()}
                    }
                    Field {
                        id: search
                        leftPadding: 42
                        placeholderText: win.t("search")
                        Glyph { x: 13; anchors.verticalCenter: parent.verticalCenter; kind: "search"; width: 18; height: 18 }
                    }
                    RowLayout {
                        visible: !!win.activeUrl
                        Glyph {kind:"servers";stroke:win.accent}
                        Caption {Layout.fillWidth:true; text:win.activeUrl.split("/")[2] || ""; font.weight:Font.DemiBold}
                        Caption {text:String(list.count);color:win.sub}
                    }
                    ListView {
                        id: list
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 0
                        clip: true
                        model: upApp.serversModel
                        ScrollBar.vertical: ScrollBar {}
                        delegate: AbstractButton {
                            id: row
                            width: list.width
                            property bool match: (model.title+" "+model.transportHint).toLowerCase().includes(search.text.trim().toLowerCase())
                            height: match?68:0
                            visible: match
                            enabled: !win.locked
                            hoverEnabled: true
                            Accessible.name: model.title
                            onClicked: {
                                win.selected=index
                                win.server=model.title
                                win.scheme=model.transportHint
                                win.tab=0
                            }
                            background: Rectangle { radius: 13; color: win.selected===index?win.tint:row.hovered?win.layer:"transparent"; border.color: row.visualFocus?win.accent:"transparent" }
                            contentItem: RowLayout {
                                spacing: 12
                                Rectangle {
                                    Layout.leftMargin: 10
                                    implicitWidth: 38
                                    implicitHeight: 38
                                    radius: 12
                                    color: win.layer
                                    Glyph {anchors.centerIn:parent;kind:"node";stroke:win.accent}
                                }
                                ColumnLayout {
                                    Layout.fillWidth:true
                                    Layout.minimumWidth:0
                                    spacing:4
                                    Caption { Layout.fillWidth:true; text:model.title; font.weight:Font.DemiBold }
                                    Caption { Layout.fillWidth:true; text:model.transportHint; font.pixelSize:11; color:win.sub }
                                }
                                Caption {text:model.latencyMs>=0?model.latencyMs+" ms":model.latencyMs===-2?"TCP ×":""; color:win.sub;font.pixelSize:12}
                                Glyph {Layout.rightMargin:12;kind:"check";visible:index===win.selected;stroke:win.accent}
                            }
                        }
                        Column {
                            width: parent.width
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 16
                            visible: !list.count && list.height>=implicitHeight
                            Glyph {kind:"servers";width:40;height:40;anchors.horizontalCenter:parent.horizontalCenter}
                            Caption {text:win.t("none");anchors.horizontalCenter:parent.horizontalCenter;color:win.sub}
                            Action {anchors.horizontalCenter:parent.horizontalCenter;text:win.t(win.activeUrl?"refresh":"add");enabled:!win.locked;onClicked:win.activeUrl?win.fetch(win.activeUrl,true):win.openLink()}
                        }
                    }
                    Caption {
                        visible:search.text.length>0 && list.count>0 && list.contentHeight===0
                        text:win.t("nothing")
                        Layout.fillWidth:true
                        horizontalAlignment:Text.AlignHCenter
                        color:win.sub
                    }
                    Caption {visible:upApp.state!=="idle"&&!upApp.connected;Layout.fillWidth:true;text:win.t(upApp.state);wrapMode:Text.Wrap;color:win.sub}
                }
            }
            Rectangle {
                id: dashboard
                anchors.right: parent.right
                width: parent.width-(sidebar.visible?sidebar.width:0)
                height: parent.height
                visible: win.tab!==2 && (!win.compact || win.tab===0)
                color: win.bg
                clip: true
                Canvas {
                    anchors.fill: parent
                    property color hue: win.accent
                    onHueChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    onPaint: {
                        let c=getContext("2d")
                        c.reset()
                        let glow=c.createRadialGradient(width/2,height*.42,0,width/2,height*.42,width*.62)
                        glow.addColorStop(0,hue)
                        glow.addColorStop(1,"transparent")
                        c.fillStyle=glow
                        c.globalAlpha=win.dark?.21:.12
                        c.fillRect(0,0,width,height)
                        c.strokeStyle=hue
                        c.lineWidth=.85
                        for(let i=0;i<34;i++){
                            c.beginPath()
                            c.globalAlpha=.07+i*.003
                            c.moveTo(-2,height*.33+i*3)
                            c.bezierCurveTo(width*.24,height*.16+i*7,width*.62,height*.87-i*6,width+2,height*.48-i*4)
                            c.stroke()
                        }
                    }
                }
                RowLayout {
                    anchors.left:parent.left
                    anchors.right:parent.right
                    anchors.margins:22
                    y:18
                    Caption {text:win.t("home");font.pixelSize:18;font.bold:true;Layout.fillWidth:true}
                    Caption {text:win.mobile?"UP":"Xray   /   SOCKS5";color:win.sub;font.pixelSize:12}
                }
                ScrollView {
                    id: scroll
                    anchors.fill:parent
                    anchors.topMargin:58
                    contentWidth:availableWidth
                    contentHeight:Math.max(dashboard.height-58,center.implicitHeight+40)
                    clip:true
                    Column {
                        id:center
                        width:Math.min(392,scroll.availableWidth-36)
                        x:(scroll.availableWidth-width)/2
                        y:Math.max(16,(dashboard.height-58-implicitHeight)/2-12)
                        spacing:16
                        Caption {
                            width:parent.width
                            text:win.t(upApp.state)
                            font.pixelSize:upApp.state==="idle"||upApp.connected?25:16
                            font.weight:Font.DemiBold
                            wrapMode:Text.Wrap
                            horizontalAlignment:Text.AlignHCenter
                        }
                        AbstractButton {
                            id:power
                            anchors.horizontalCenter:parent.horizontalCenter
                            width:Math.min(center.width,Math.max(158,Math.min(258,(dashboard.height-58)*.4)))
                            height:width
                            enabled:!upApp.busy
                            hoverEnabled:true
                            Accessible.name:call.text
                            onClicked:win.action()
                            scale:down?.96:hovered?1.025:1
                            Behavior on scale { NumberAnimation {duration:125} }
                            background:Rectangle {
                                radius:width/2
                                color:"transparent"
                                border.color:Qt.alpha(win.accent,.3)
                                Rectangle {
                                    anchors.centerIn:parent
                                    width:parent.width*.87
                                    height:width
                                    radius:width/2
                                    color:Qt.alpha(win.accent,.12)
                                    border.color:Qt.alpha(win.accent,.35)
                                    Rectangle {
                                        anchors.centerIn:parent
                                        width:parent.width*.83
                                        height:width
                                        radius:width/2
                                        color:win.bg
                                        border.width:power.visualFocus?5:3
                                        border.color:win.accent
                                        Glyph {kind:"power";anchors.centerIn:parent;width:parent.width*.42;height:width;stroke:win.accent}
                                    }
                                }
                            }
                        }
                        Caption {
                            width:parent.width
                            horizontalAlignment:Text.AlignHCenter
                            font.pixelSize:18
                            font.weight:Font.DemiBold
                            text:win.selected>=0?win.server:win.t(list.count?"choose":"none")
                        }
                        Caption {
                            width:parent.width
                            horizontalAlignment:Text.AlignHCenter
                            color:win.sub
                            text:(win.scheme?win.scheme+"    /    ":"")+"127.0.0.1:"+options.port+(upApp.connected?"    "+Math.floor(win.seconds/60)+":"+("0"+win.seconds%60).slice(-2):"")
                            wrapMode:Text.Wrap
                        }
                        Action {
                            id:call
                            width:Math.min(290,parent.width)
                            anchors.horizontalCenter:parent.horizontalCenter
                            primary:true
                            enabled:!upApp.busy
                            text:win.t(upApp.connected?"stop":win.selected>=0?"start":list.count?"choose":"add")
                            onClicked:win.action()
                        }
                        Action {
                            anchors.horizontalCenter:parent.horizontalCenter
                            visible:win.selected>=0
                            text:win.t("probe")
                            onClicked:{upApp.probe(win.selected);if(win.compact)win.tab=1}
                        }
                        Caption {width:parent.width;horizontalAlignment:Text.AlignHCenter;wrapMode:Text.Wrap;text:win.t("scope");color:win.sub;font.pixelSize:12}
                        Action {visible:options.notify && ["available","updated"].includes(upApp.updateState);text:win.t(upApp.updateState);anchors.horizontalCenter:parent.horizontalCenter;onClicked:win.tab=2}
                    }
                }
            }
            ScrollView {
                id: settings
                visible:win.tab===2
                anchors.fill:parent
                contentWidth:availableWidth
                contentHeight:form.implicitHeight+60
                clip:true
                ColumnLayout {
                    id:form
                    y:24
                    width:Math.min(570,settings.availableWidth-44)
                    x:(settings.availableWidth-width)/2
                    spacing:14
                    Caption {text:win.t("settings");font.pixelSize:26;font.bold:true}
                    Caption {text:win.t("theme");color:win.sub}
                    GridLayout {
                        columns:form.width<390?1:3
                        Layout.fillWidth:true
                        Repeater {
                            model:["auto","dark","light"]
                            Action {Layout.fillWidth:true;Layout.preferredWidth:1;text:win.t(modelData);primary:prefs.theme===modelData;onClicked:{prefs.theme=modelData;prefs.sync()}}
                        }
                    }
                    Caption {text:win.t("language");color:win.sub}
                    ComboBox {
                        id:language
                        Layout.fillWidth:true
                        implicitHeight:46
                        property var codes:["auto"].concat(Object.keys(translations))
                        model:codes.map(k=>k==="auto"?win.t("auto"):translations[k].name||k)
                        currentIndex:Math.max(0,codes.indexOf(prefs.language))
                        onActivated:function(i){prefs.language=codes[i];prefs.sync()}
                    }
                    Caption {text:win.t("port");color:win.sub}
                    SpinBox {textFromValue:function(v,locale){return String(v)};Layout.fillWidth:true;implicitHeight:44;enabled:!win.locked;editable:true;from:1024;to:65535;value:options.port;onValueModified:options.port=value}
                    Caption {visible:!win.mobile;text:win.t("updates");font.pixelSize:20;font.bold:true;Layout.topMargin:8}
                    Caption {visible:!win.mobile;text:"XTLS/Xray-core   /   GitHub Releases";color:win.sub;font.pixelSize:12;Layout.fillWidth:true;wrapMode:Text.Wrap}
                    Caption {visible:!win.mobile;text:win.t("days");Layout.fillWidth:true;wrapMode:Text.Wrap;color:win.sub}
                    SpinBox {visible:!win.mobile;Layout.fillWidth:true;implicitHeight:44;editable:true;from:0;to:2147483647;value:options.days;onValueModified:{options.days=value;options.sync()}}
                    Switch {visible:!win.mobile;text:win.t("install");checked:options.install;onToggled:{options.install=checked;options.sync()}}
                    Switch {visible:!win.mobile;text:win.t("notify");checked:options.notify;onToggled:{options.notify=checked;options.sync()}}
                    Action {
                        visible:!win.mobile
                        Layout.fillWidth:true
                        text:win.t(upApp.updateState==="available"?"apply":"check")
                        enabled:upApp.updateState!=="checking"
                        onClicked:upApp.checkCore(upApp.updateState==="available")
                    }
                    Caption {Layout.fillWidth:true;wrapMode:Text.Wrap;text:win.t(upApp.updateState);color:win.sub}
                    Action {visible:!!win.activeUrl;enabled:!win.locked;Layout.fillWidth:true;text:win.t("clear");onClicked:{upApp.forget();prefs.subscriptionUrl="";prefs.sync();win.pending="";win.activeUrl="";entry.clear();win.selected=-1;win.server="";win.scheme=""}}
                }
            }
        }
    }
    Popup {
        id:modal
        modal:true
        anchors.centerIn:Overlay.overlay
        padding:20
        width:Math.min(win.width-24,450)
        background:Rectangle {color:win.side;radius:20;border.color:win.edge}
        onOpened:entry.forceActiveFocus()
        onClosed:{entry.clear();win.editingLink=false}
        contentItem:ColumnLayout {
            spacing:12
            RowLayout {
                Caption {Layout.fillWidth:true;text:win.t("add");font.pixelSize:18;font.bold:true}
                IconKey {kind:"close";text:win.t("close");onClicked:modal.close()}
            }
            Caption {Layout.fillWidth:true;wrapMode:Text.Wrap;color:win.sub;text:win.t("hint")}
            Field {id:entry;placeholderText:"https://";echoMode:TextInput.Password;onAccepted:if(!win.locked)win.fetch(text,keep.checked)}
            RowLayout {
                CheckBox {id:keep;Accessible.name:win.t("remember")}
                Caption {Layout.fillWidth:true;wrapMode:Text.Wrap;text:win.t("remember");font.pixelSize:12}
            }
            Caption {Layout.fillWidth:true;wrapMode:Text.Wrap;visible:upApp.state!=="idle";text:win.t(upApp.state);color:win.sub}
            Action {primary:true;Layout.fillWidth:true;text:win.t("load");enabled:!win.locked;onClicked:win.fetch(entry.text,keep.checked)}
        }
    }
}
