import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: win
    property bool mobile: false
    width: mobile?390:1120
    height: mobile?790:730
    minimumWidth: mobile?280:600
    minimumHeight: mobile?320:450
    visible:true
    title:"UP"
    font.pixelSize:14
    color:bg
    readonly property var api: upApp
    readonly property var catalogs:translations
    property alias prefs:appearance
    property alias opts:options
    Settings {
        id:appearance
        location:configFile
        category:"Appearance"
        property string language:"auto"
        property string theme:"auto"
        property string subscriptionUrl:""
    }
    Settings {
        id:options
        location:configFile
        category:"Proxy"
        property int port:10808
        property int days:1
        property bool install:true
        property bool notify:true
        property double lastCheck:0
        property double lastAttempt:0
        property string mode:"proxy"
        property bool localDns:false
        property bool udp:false
        property bool landscape:true
        property bool dense:false
        property bool showProtocol:true
        property bool sortNames:false
        onSortNamesChanged:if(win.api)win.api.sortNames(sortNames)
        property bool hideHost:false
        property bool onLaunch:false
        property int hours:0
        property bool showLatency:true
        property bool autoProbe:false
        property int timeout:4
    }
    readonly property bool compact:mobile || width<824
    readonly property int gutter:width<500?18:width<940?24:32
    readonly property bool dark:prefs.theme==="dark" || (prefs.theme!=="light" && platformHints.colorScheme!==Qt.ColorScheme.Light)
    readonly property string localeCode:prefs.language==="auto"?systemLanguageName.split(/[-_]/)[0].toLowerCase():prefs.language
    readonly property var dict:catalogs[localeCode]||catalogs.en
    function t(key){return dict[key]||catalogs.en[key]||key}
    readonly property color bg:dark?"#121a19":"#f1f3ee"
    readonly property color side:dark?"#182220":"#fafaf5"
    readonly property color layer:dark?"#25332f":"#e6ebe4"
    readonly property color tint:dark?"#203f36":"#daeae2"
    readonly property color edge:dark?"#32413c":"#d1dad2"
    readonly property color ink:dark?"#f1f4ec":"#142b25"
    readonly property color sub:dark?"#acbdb6":"#52665e"
    readonly property color accent:dark?"#92dabc":"#15654f"
    readonly property color contrastInk:dark?"#102d23":"#f4fcf6"
    palette.window:side
    palette.windowText:ink
    palette.text:ink
    palette.buttonText:ink
    palette.button:layer
    palette.base:layer
    palette.placeholderText:sub
    palette.highlight:dark?"#296b58":"#166850"
    palette.highlightedText:"#f5f8f6"
    readonly property bool locked:api.connected||api.busy
    readonly property bool updating:["checking","downloading"].includes(api.updateState)
    readonly property string mode:mobile||!["xray","sing","tun2proxy"].includes(options.mode)?"proxy":options.mode
    readonly property string modeLabel:mode==="proxy"?t("proxy")+"    /    SOCKS5":"TUN    /    "+modeName(mode)
    function modeName(key){return ({"proxy":t("proxy"),"tun":"TUN","xray":"Xray TUN","sing":"Sing-box","tun2proxy":"tun2proxy"})[key]}
    function hasHelper(key){return api.updateState!=="downloading" && api.available(key)}
    readonly property bool ready:mode==="proxy"||mode==="xray"||hasHelper(mode)
    property int tab:0
    property int selected:-1
    property int latency:-1
    property string server:""
    property string scheme:""
    property string activeUrl:prefs.subscriptionUrl
    property string pending:""
    property bool remember:false
    property int seconds:0
    property double lastFetch:Date.now()
    property bool hasNodes:false
    property string previous:""
    readonly property string elapsed:Math.floor(seconds/3600)+":"+String(Math.floor(seconds/60)%60).padStart(2,"0")+":"+String(seconds%60).padStart(2,"0")
    function ms(v){return v===-1?"":v===-3?"…":v<0?"TCP ×":v+" ms"}
    function measure(){
        if(selected>=0){latency=-3;api.probe(selected,options.timeout)}
    }
    function choose(row,name,protocol,ms){
        selected=row
        server=name
        scheme=protocol
        latency=ms
        tab=0
        if(options.autoProbe && options.showLatency)measure()
    }
    function openSettings(section){settings.category=section;tab=2}
    function openLink(){
        entry.text=activeUrl
        keep.checked=!!prefs.subscriptionUrl
        modal.open()
    }
    function fetch(url,save){
        if(locked)return
        lastFetch=Date.now()
        pending=url.trim()
        remember=save
        api.fetchSubscription(pending)
    }
    function refresh(){if(activeUrl)fetch(activeUrl,!!prefs.subscriptionUrl)}
    function resetServer(){selected=-1;server="";scheme="";latency=-1;servers.clear()}
    function forget(){
        if(locked)return
        api.forget()
        prefs.subscriptionUrl=""
        prefs.sync()
        activeUrl=""
        pending=""
        hasNodes=false
        resetServer()
        entry.clear()
    }
    function action(){
        if(api.connected)api.disconnectCore()
        else if(selected<0 && !hasNodes){if(activeUrl)refresh();else {tab=1;servers.focusLink()}}
        else if(selected<0){tab=1;servers.focusSearch()}
        else if(!ready)openSettings("connection")
        else api.startServer(selected,options.port,mode,options.udp,options.localDns)
    }
    function schedule(){
        const now=Date.now()
        if(!locked && !modal.opened && activeUrl && options.hours>0 && now-lastFetch>=options.hours*3600000)refresh()
        if(!mobile && options.days>0 && !updating &&
           (options.lastCheck>now || now-options.lastCheck>=86400000*options.days) &&
           (options.lastAttempt>now || now-options.lastAttempt>=3600000)){
            options.lastAttempt=now
            options.sync()
            api.checkCore(options.install)
        }
    }
    Component.onCompleted:{
        api.sortNames(options.sortNames)
        if(options.onLaunch && prefs.subscriptionUrl)refresh()
        schedule()
    }
    Timer {interval:60000;running:true;repeat:true;onTriggered:win.schedule()}
    Timer {interval:1000;running:win.api.connected;repeat:true;onTriggered:win.seconds++}
    Connections {
        target:win.api
        function onMeasured(row,ms){if(win.selected===row)win.latency=ms}
        function onChanged(){
            if(!win.api.connected)win.seconds=0
            if(win.previous===win.api.updateState)return
            win.previous=win.api.updateState
            if(["available","updated","current"].includes(win.previous)){
                options.lastCheck=Date.now()
                options.sync()
            }
        }
        function onLoaded(){
            win.activeUrl=win.pending
            win.hasNodes=true
            appearance.subscriptionUrl=win.remember?win.pending:""
            appearance.sync()
            win.resetServer()
            if(modal.opened || win.tab!==2)win.tab=1
            modal.close()
            entry.clear()
        }
    }
    Rectangle {
        id:screen
        anchors.fill:parent
        color:win.bg
        Rectangle {
            id:nav
            width:parent.width
            height:win.compact?58:70
            color:win.side
            Rectangle {anchors.bottom:parent.bottom;height:1;width:parent.width;color:win.edge}
            RowLayout {
                anchors.fill:parent
                anchors.leftMargin:win.compact?8:win.gutter
                anchors.rightMargin:win.compact?8:win.gutter
                spacing:win.compact?0:12
                Image {visible:!win.compact;source:"qrc:/up.png";Layout.preferredWidth:36;Layout.preferredHeight:36}
                Word {visible:!win.compact;text:"UP";font.pixelSize:23;font.bold:true;Layout.rightMargin:36}
                Repeater {
                    model:win.compact?[0,1,2]:[0,2]
                    delegate:AbstractButton {
                        id:link
                        required property int modelData
                        property bool current:win.tab===modelData || (!win.compact && modelData===0 && win.tab===1)
                        Layout.fillHeight:true
                        Layout.fillWidth:win.compact
                        Layout.preferredWidth:win.compact?1:tabLabel.implicitWidth+34
                        Layout.minimumWidth:0
                        text:win.t(["home","servers","settings"][modelData])
                        onClicked:win.tab=modelData
                        contentItem:Word {
                            id:tabLabel
                            text:link.text
                            font.pixelSize:win.compact?13:15
                            fontSizeMode:Text.HorizontalFit
                            minimumPixelSize:10
                            font.weight:Font.DemiBold
                            color:link.current?win.ink:win.sub
                            horizontalAlignment:Text.AlignHCenter
                        }
                        background:Item {
                            Rectangle {visible:link.current||link.visualFocus;anchors.bottom:parent.bottom;width:parent.width;height:3;color:win.accent}
                        }
                    }
                }
                Item {visible:!win.compact;Layout.fillWidth:true}
                Word {visible:!win.compact;text:win.modeLabel;color:win.sub;Layout.maximumWidth:220}
            }
        }
        Item {
            y:nav.height
            width:parent.width
            height:parent.height-y
            ConnectionPane {
                id:connection
                app:win
                visible:win.tab!==2 && (!win.compact || win.tab===0)
                width:win.compact?parent.width:Math.round(parent.width*.485)
                height:parent.height
            }
            ServerPane {
                id:servers
                app:win
                visible:win.tab!==2 && (!win.compact || win.tab===1)
                x:win.compact?0:connection.width
                width:parent.width-x
                height:parent.height
            }
            PreferencesPane {id:settings;app:win;visible:win.tab===2;anchors.fill:parent}
        }
    }
    Popup {
        id:modal
        modal:true
        focus:true
        anchors.centerIn:Overlay.overlay
        padding:20
        width:Math.min(win.width-24,450)
        background:Rectangle {color:win.side;radius:6;border.color:win.edge}
        onOpened:entry.forceActiveFocus()
        onClosed:entry.clear()
        contentItem:ColumnLayout {
            spacing:12
            RowLayout {
                Word {Layout.fillWidth:true;text:win.t("add");font.pixelSize:18;font.bold:true}
                UpButton {app:win;quiet:true;text:"×";implicitWidth:40;Accessible.name:win.t("close");onClicked:modal.close()}
            }
            Word {Layout.fillWidth:true;wrapMode:Text.Wrap;color:win.sub;text:win.t("hint")}
            TextField {
                id:entry
                Layout.fillWidth:true
                implicitHeight:44
                placeholderText:"https://"
                echoMode:TextInput.Password
                inputMethodHints:Qt.ImhSensitiveData|Qt.ImhNoPredictiveText
                onAccepted:win.fetch(text,keep.checked)
            }
            RowLayout {
                CheckBox {id:keep;Accessible.name:win.t("remember")}
                Word {Layout.fillWidth:true;wrapMode:Text.Wrap;text:win.t("remember");font.pixelSize:12}
            }
            Word {Layout.fillWidth:true;wrapMode:Text.Wrap;visible:win.api.state!=="idle";text:win.t(win.api.state);color:win.sub}
            UpButton {app:win;primary:true;Layout.fillWidth:true;text:win.t("load");enabled:!win.locked && !!entry.text.trim();onClicked:win.fetch(entry.text,keep.checked)}
        }
    }
}
