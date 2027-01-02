import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: win
    property bool mobile: false
    width: mobile?390:1000
    height: mobile?790:698
    minimumWidth: mobile?280:600
    minimumHeight: mobile?320:450
    visible:true
    readonly property string buildTag:Qt.application.version||"&&"
    title:"UP "+buildTag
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
        property string subscriptionName:""
        property bool conceal:false
    }
    Settings {
        id:options
        location:configFile
        category:"Proxy"
        property int port:10808
        property int appDays:1
        property bool appInstall:true
        property bool appNotify:true
        property double appChecked:0
        property double appAttempt:0
        property int days:1
        property bool install:true
        property bool notify:true
        property double lastCheck:0
        property double lastAttempt:0
        property string mode:"proxy"
        property bool localDns:false
        property bool udp:false
        property bool localAuth:false
        property bool manualNetwork:false
        property bool mux:false
        property int ip:0
        property bool motion:true
        property bool dense:false
        property bool showProtocol:false
        property bool sortNames:false
        onSortNamesChanged:if(win.api)win.api.sortNames(sortNames)
        property bool hideHost:true
        property bool onLaunch:false
        property int hours:0
        property bool showLatency:true
        property int ipPolicy:1
        property bool autoProbe:false
        property int timeout:4
    }
    readonly property bool compact:mobile || width<760
    readonly property int gutter:width<500?13:24
    readonly property bool dark:prefs.theme==="dark" || (prefs.theme!=="light" && platformHints.colorScheme!==Qt.ColorScheme.Light)
    readonly property string localeCode:prefs.language==="auto"?systemLanguageName.split(/[-_]/)[0].toLowerCase():prefs.language
    readonly property var dict:catalogs[localeCode]||catalogs.en
    function t(key){return dict[key]||catalogs.en[key]||key}
    readonly property color bg:dark?"#181818":"#f5f5f7"
    readonly property color side:dark?"#202020":"#edeef2"
    readonly property color rowBg:dark?"#272727":"#ffffff"
    readonly property color panel:dark?"#363636":"#e6e7ea"
    readonly property color layer:dark?"#454545":"#dcdde4"
    readonly property color tint:dark?"#474747":"#dedcf4"
    readonly property color edge:dark?"#464646":"#cccdd4"
    readonly property color ink:dark?"#f7f7f8":"#15161b"
    readonly property color sub:dark?"#b6b6bc":"#575963"
    readonly property color accent:dark?"#8074ff":"#6558db"
    readonly property color contrastInk:"#ffffff"
    palette.window:side
    palette.windowText:ink
    palette.text:ink
    palette.buttonText:ink
    palette.button:layer
    palette.base:layer
    palette.placeholderText:sub
    palette.highlight:"#6558db"
    palette.highlightedText:"#f5f8f6"
    readonly property int effectivePolicy:options.manualNetwork?0:options.ipPolicy
    readonly property bool authConflict:options.localAuth && (mode!=="proxy" || options.udp)
    readonly property bool locked:api.connected||api.busy||api.ipBusy
    readonly property bool checkingApp:["appChecking","appDownloading"].includes(api.appUpdateState)
    readonly property string updateMessage:t(api.appUpdateState)+(api.releaseTag?"   "+api.releaseTag:"")
    readonly property bool updating:["checking","downloading"].includes(api.updateState)
    readonly property string mode:mobile||!["xray","sing","tun2proxy"].includes(options.mode)?"proxy":options.mode
    readonly property string modeLabel:mode==="proxy"?t("proxy"): "TUN  -  "+modeName(mode)
    function modeName(key){return ({"proxy":t("proxy"),"tun":"TUN","xray":"Xray TUN","sing":"Sing-box","tun2proxy":"tun2proxy"})[key]}
    function hasHelper(key){return api.updateState!=="downloading" && api.available(key)}
    readonly property bool ready:mode==="proxy"||mode==="xray"||hasHelper(mode)
    property int tab:mobile?0:1
    property int selected:-1
    property int latency:-1
    property string server:""
    property string scheme:""
    readonly property bool tcpProbe:!scheme.startsWith("HY2 /")
    property string activeUrl:prefs.subscriptionUrl
    property string pending:""
    property bool remember:false
    property string name:prefs.subscriptionName
    property bool localHidden:false
    property bool feedHidden:prefs.conceal
    readonly property bool hideDetails:localHidden || feedHidden
    property bool exporting:false
    property string exportResult:""
    property bool userLoad:false
    property string pendingName:""
    property bool pendingHidden:false
    property int seconds:0
    property double started:0
    property double lastSample:0
    property var samples:[]
    property var totals:[]
    property var rates:[]
    property var versions:({})
    property var events:[]
    property string lastState:""
    property string licenseText:upLicense
    property string device:upDevice
    readonly property string kernelInfo:upKernel
    readonly property string architecture:upArch
    readonly property string notice:{
        if(!["idle","online"].includes(api.state))return t(api.state)
        if(opts.appNotify && ["appAvailable","appManual","appReady","appError"].includes(api.appUpdateState))return updateMessage
        if(opts.notify && ["available","updated","updateError"].includes(api.updateState))return t(api.updateState)
        if(authConflict)return t("authConflict")
        if(!ready)return t("missing")
        return ""
    }
    property bool waitingIp:false
    property string baseline:""
    property bool pendingStart:false
    readonly property var ipModes:[t("off"),t("exitOnly"),t("bothIps")]
    property bool revealIp:false
    onActiveChanged:if(!active)revealIp=false
    Timer {interval:30000;running:win.revealIp;onTriggered:win.revealIp=false}
    function clearLog(){
        events=[]
        baseline=""
        pendingStart=false
        waitingIp=false
        revealIp=false
    }
    function checkAddress(via){
        if(options.manualNetwork || api.ipBusy || api.busy || via!==api.connected)return false
        if(!via)baseline=""
        revealIp=false
        waitingIp=true
        if(!api.checkIp(via)){
            waitingIp=false
            note("address","ipError")
            return false
        }
        return true
    }
    function setOption(key,value){
        const allowed=["theme","language","mode","ip","port","timeout","hours","appDays","days",
                       "ipPolicy","localDns","motion","showProtocol","dense","hideHost","sortNames","onLaunch",
                       "showLatency","autoProbe","mux","udp","localAuth","manualNetwork","appInstall","install","appNotify","notify"]
        if(!allowed.includes(key))return
        const group=["language","theme"].includes(key)?appearance:options
        const old=group[key]
        if(old===value)return
        group[key]=value
        group.sync()
        const labels={appDays:"appUpdates",appInstall:"appUpdates",appNotify:"appUpdates",days:"updates",install:"updates",notify:"updates",ip:"preferredIp"}
        const label=labels[key]||key
        const extra=({appDays:"days",appInstall:"install",appNotify:"notify",days:"days",install:"install",notify:"notify"})[key]
        function display(v){
            if(typeof v==="boolean")return t(v?"on":"off")
            if(key==="mode")return modeName(v)
            if(key==="ipPolicy")return ipModes[v]||t("off")
            if(key==="ip")return [t("auto"),"IPv4","IPv6"][v]
            if(key==="language")return catalogs[v]?catalogs[v].name:t("auto")
            if(key==="theme")return t(v)
            return String(v)
        }
        note("settings",label,(extra?t(extra)+"    ":"")+display(old)+"  →  "+display(value))
    }
    function note(group,key,detail){
        events=[{time:Qt.formatDateTime(new Date(),"dd.MM hh:mm:ss"),group:group,key:key,detail:detail||""}].concat(events.slice(0,249))
    }
    function sample(){
        seconds=Math.floor((Date.now()-started)/1000)
        if(mode==="proxy")return
        let now=api.tunnelCounters()
        if(now.length===2 && samples.length===2){
            const r=[Math.max(0,now[0]-samples[0]),Math.max(0,now[1]-samples[1])]
            totals=[totals[0]+r[0],totals[1]+r[1]]
            const elapsedMs=Math.max(1,Date.now()-lastSample)
            rates=r.map(v=>v*1000/elapsedMs)
        } else {totals=now.length===2?[0,0]:[];rates=[]}
        lastSample=Date.now()
        samples=now
    }
    function flag(title){
        const chars=title.trim()
        if(chars.length<4)return ""
        const a=chars.codePointAt(0)-127462,b=chars.codePointAt(2)-127462
        if(a<0||b<0||a>25||b>25)return ""
        const code=String.fromCharCode(a+65,b+65)
        return ["NL","RU","DE","FR","IT","UA","PL","AT","JP","SE","FI","NO","US"].includes(code)?code:""
    }
    function cleanTitle(title){return flag(title)?title.trim().slice(4).trim():title}
    function reset(){
        if(locked || updating)return
        forget()
        prefs.theme="auto";prefs.language="auto";prefs.sync()
        const defaults={port:10808,appDays:1,appInstall:true,appNotify:true,appChecked:0,appAttempt:0,days:1,install:true,notify:true,lastCheck:0,lastAttempt:0,mode:"proxy",localDns:false,udp:false,localAuth:false,manualNetwork:false,mux:false,ip:0,motion:true,dense:false,showProtocol:false,sortNames:false,hideHost:true,onLaunch:false,hours:0,showLatency:true,ipPolicy:1,autoProbe:false,timeout:4}
        for(let key in defaults)options[key]=defaults[key]
        options.sync()
        clearLog();samples=[];totals=[];rates=[];started=0;seconds=0
        tab=1
    }
    property double lastFetch:Date.now()
    property bool hasNodes:false
    property string previous:""
    readonly property string elapsed:String(Math.floor(seconds/3600)).padStart(2,"0")+":"+String(Math.floor(seconds/60)%60).padStart(2,"0")+":"+String(seconds%60).padStart(2,"0")
    function ms(v){return v===-1?"":v===-3?"…":v<0?"TCP ×":v+" ms"}
    function measure(){
        if(tcpProbe && selected>=0 && !locked){latency=-3;api.probe(selected,options.timeout)}
    }
    function choose(row,name,protocol,ms){
        selected=row
        server=name
        scheme=protocol
        latency=ms
        tab=compact?0:1
        if(!options.manualNetwork && options.autoProbe && options.showLatency)measure()
    }
    function openSettings(section){settings.category=section;tab=2}
    function openPrivacy(){
        activity.filter="audit"
        activity.summary=false
        tab=4
    }
    function openLink(edit){
        if(!locked)form.begin(edit)
    }
    function fetch(url,save,aliasName,hidden,manual,format){
        if(locked)return
        lastFetch=Date.now()
        pending=format && format!=="subscription"?"":url.trim()
        pendingName=aliasName.trim()
        pendingHidden=hidden
        remember=save && /^https:\/\//i.test(pending)
        userLoad=manual
        if(format && format!=="subscription")api.importProfiles(url,format==="json")
        else api.fetchSubscription(pending)
    }
    function refresh(){if(activeUrl)fetch(activeUrl,!!prefs.subscriptionUrl,name,feedHidden,false)}
    function resetServer(){selected=-1;server="";scheme="";latency=-1;servers.clear()}
    function forget(){
        if(locked)return
        api.forget()
        prefs.subscriptionUrl=""
        prefs.sync()
        activeUrl=""
        pending=""
        pendingName=""
        hasNodes=false
        resetServer()
        name="";localHidden=false;feedHidden=false;prefs.conceal=false;prefs.subscriptionName="";prefs.sync()
    }
    function action(){
        if(api.connected)api.disconnectCore()
        else if(api.ipBusy)return
        else if(selected<0 && !hasNodes){if(activeUrl)refresh();else openLink()}
        else if(selected<0){tab=1;servers.focusSearch()}
        else if(authConflict)openSettings("inbound")
        else if(!ready)openSettings("connection")
        else {
            baseline=""
            if(effectivePolicy===2){
                pendingStart=true
                if(checkAddress(false))return
                pendingStart=false
            }
            startSelected()
        }
    }
    function startSelected(){
        if(locked || selected<0 || !ready)return
        if(latency===-3)latency=-1
        api.startServer(selected,options.port,mode,{localAuth:options.localAuth,udp:options.udp,localDns:options.localDns,mux:options.mux,ip:["auto","IPv4","IPv6"][options.ip]})
    }
    function schedule(){
        if(options.manualNetwork || locked || form.visible)return
        const now=Date.now()
        if(!locked && !form.visible && activeUrl && options.hours>0 && now-lastFetch>=options.hours*3600000)refresh()
        if(!locked && !checkingApp && api.appUpdateState!=="appReady" && options.appDays>0 &&
           (options.appChecked>now || now-options.appChecked>=86400000*options.appDays) &&
           (options.appAttempt>now || now-options.appAttempt>=3600000)){
            options.appAttempt=now
            options.sync()
            api.checkApp(!mobile && options.appInstall && buildTag!=="&&",true)
        }
        if(!mobile && !locked && options.days>0 && !updating &&
           (options.lastCheck>now || now-options.lastCheck>=86400000*options.days) &&
           (options.lastAttempt>now || now-options.lastAttempt>=3600000)){
            options.lastAttempt=now
            options.sync()
            api.checkCore(options.install)
        }
    }
    Component.onCompleted:{
        note("main","opened")
        api.sortNames(options.sortNames)
        if(!options.manualNetwork && options.onLaunch && prefs.subscriptionUrl)refresh()
    }
    Timer {interval:15000;running:true;onTriggered:win.schedule()}
    Timer {interval:60000;running:true;repeat:true;onTriggered:win.schedule()}
    Timer {interval:1000;running:win.api.connected;repeat:true;onTriggered:win.sample()}
    Connections {
        target:win.api
        function onIpChecked(via,address){
            if(!win.waitingIp)return
            win.waitingIp=false
            if(!address)win.note("address","ipError")
            else win.note("address",via?"ipAfter":"ipBefore",address)
            if(via){
                if(address && win.baseline)win.note("address",address===win.baseline?"ipSame":"ipChanged")
                win.baseline=""
            }else if(win.pendingStart){
                win.baseline=address
                win.pendingStart=false
                win.startSelected()
            }
        }
        function onExported(name){
            win.exporting=false
            win.exportResult=name?"data/exports/"+name:win.t("exportError")
            win.note("settings",name?"exported":"exportError")
            servers.showExport()
        }
        function onMeasured(row,ms){if(win.selected===row)win.latency=ms}
        function onVersionRead(name,value){
            let next=Object.assign({},win.versions)
            next[name]=value
            win.versions=next
        }
        function onAppUpdateChanged(){
            const key=win.api.appUpdateState
            if(key)win.note("main",key)
            if(["appCurrent","appAvailable","appManual","appReady","appMissing"].includes(key)){
                options.appChecked=Date.now()
                options.sync()
            }
        }
        function onChanged(){
            const s=win.api.state
            if(s!=="loading" && s!=="idle")win.pending=""
            if(s!=="online" && s!=="starting")win.baseline=""
            if(s!==win.lastState){
                win.lastState=s
                win.note(["loading","badUrl","badJson","badInput","networkError","empty","invalidVpn","amneziaFree","amneziaService","amneziaAwg","amneziaUnsupported","duplicate","tooMany"].includes(s)?"subscription":win.mode==="proxy"?"core":"tunnel",s)
                if(s==="online"){
                    win.started=Date.now();win.samples=[];win.totals=[];win.rates=[]
                    win.sample()
                    if(win.effectivePolicy===1 || win.effectivePolicy===2)win.checkAddress(true)
                    else win.baseline=""
                }else win.rates=[]
            }
            if(win.previous===win.api.updateState)return
            win.previous=win.api.updateState
            if(win.previous)win.note("core",win.previous)
            if(["available","updated","current"].includes(win.previous)){
                options.lastCheck=Date.now()
                options.sync()
            }
        }
        function onLoaded(){
            win.hasNodes=true
            if(win.pending){
                win.activeUrl=win.pending
                win.name=win.pendingName
                win.feedHidden=win.pendingHidden
                appearance.subscriptionUrl=win.remember?win.pending:""
                appearance.subscriptionName=win.remember?win.name:""
                appearance.conceal=win.remember&&win.feedHidden
                appearance.sync()
            }else win.localHidden=win.localHidden||win.pendingHidden
            win.pending=""
            win.pendingName=""
            win.resetServer()
            if(win.userLoad){
                const first=win.api.firstProfile()
                if(first.title){win.selected=first.row;win.server=first.title;win.scheme=first.protocol}
            }
            win.note("subscription","loaded")
            if(win.userLoad||win.tab<2)win.tab=1
            form.dismiss()
        }
    }
    onTabChanged:{
        revealIp=false
        if(tab===5 && api)api.readVersions()
        if(options.motion && visible)reveal.restart()
    }
    NumberAnimation {id:reveal;target:body;property:"opacity";from:0.44;to:1;duration:165;easing.type:Easing.OutCubic}
    Shortcut {sequence:"Ctrl+L";enabled:win.tab===4 && !form.visible && !win.api.ipBusy;onActivated:win.clearLog()}
    Shortcut {sequence:"Ctrl+R";enabled:win.tab===4 && !form.visible;onActivated:activity.report()}
    Shortcut {sequence:"Escape";onActivated:{if(form.visible && !win.api.busy)form.dismiss();else win.tab=1}}
    Rectangle {
        id:screen
        anchors.fill:parent
        color:win.bg
        SideBar {id:rail;app:win;height:parent.height;enabled:!form.visible}
        Item {
            id:body
            enabled:!form.visible
            x:rail.width
            width:parent.width-x
            height:parent.height
            ServerPane {
                id:servers
                app:win
                visible:win.tab===1
                width:win.compact?parent.width:Math.round(parent.width*.5)
                height:parent.height
            }
            ConnectionPane {
                app:win
                visible:win.tab===0||(!win.compact && win.tab===1)
                x:servers.visible?servers.width:0
                width:parent.width-x
                height:parent.height
            }
            PreferencesPane {id:settings;app:win;visible:win.tab===2;anchors.fill:parent}
            ActivityPage {id:activity;app:win;visible:win.tab>=3;anchors.fill:parent}
        }
        SubscriptionForm {id:form;app:win;visible:false;anchors.fill:parent}
    }
}
