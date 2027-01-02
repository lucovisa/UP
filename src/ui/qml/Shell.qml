import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: win
    property bool mobile: false
    readonly property var vault:typeof upVault!=="undefined"?upVault:null
    readonly property bool vaultLocked:!!vault && vault.present && !vault.ready
    readonly property bool legacyFeeds:!!vault && !vault.present && (!!prefs.savedFeeds || !!prefs.subscriptionUrl)
    property bool saveFailed:false
    property bool logoError:false
    property int attemptedPort:0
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
        property string savedFeeds:""
        property string subscriptionName:""
        property bool conceal:false
        property bool brandedLauncher:true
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
        property bool showProtocol:true
        property bool sortNames:false
        onSortNamesChanged:if(win.api)win.api.sortNames(sortNames)
        property bool hideHost:true
        property bool onLaunch:false
        property int hours:0
        property bool showLatency:true
        property int ipPolicy:0
        property bool autoProbe:false
        property int timeout:4
    }
    readonly property bool compact:mobile || width<760
    readonly property int gutter:width<500?13:24
    readonly property bool dark:prefs.theme==="dark" || (prefs.theme!=="light" && platformHints.colorScheme!==Qt.ColorScheme.Light)
    readonly property string localeCode:prefs.language==="auto"?systemLanguageName.split(/[-_]/)[0].toLowerCase():prefs.language
    readonly property var dict:catalogs[localeCode]||catalogs.en
    readonly property var mods: typeof upMods !== "undefined" ? upMods : null
    readonly property var modValues: mods ? mods.values : ({})
    readonly property var modLabels: (modValues.labels || {})[catalogs[localeCode] ? localeCode : "en"] || ({})
    function t(key){return modLabels[key]||dict[key]||catalogs.en[key]||key}
    readonly property color bg:dark?"#181818":"#f5f5f7"
    readonly property color side:dark?"#202020":"#edeef2"
    readonly property color rowBg:dark?"#272727":"#ffffff"
    readonly property color panel:dark?"#363636":"#e6e7ea"
    readonly property color layer:dark?"#454545":"#dcdde4"
    readonly property color tint:dark?"#474747":"#dedcf4"
    readonly property color edge:dark?"#464646":"#cccdd4"
    readonly property color ink:dark?"#f7f7f8":"#15161b"
    readonly property color sub:dark?"#b6b6bc":"#575963"
    readonly property color accent:dark?(modValues.accentDark || "#8074ff"):(modValues.accentLight || "#6558db")
    readonly property color contrastInk:"#ffffff"
    palette.window:side
    palette.windowText:ink
    palette.text:ink
    palette.buttonText:ink
    palette.button:layer
    palette.base:layer
    palette.placeholderText:sub
    palette.highlight:accent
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
    property string activeUrl:""
    property string pending:""
    property bool remember:false
    property string name:""
    property bool localHidden:false
    property bool feedHidden:false
    readonly property bool hideDetails:localHidden || groups.some(g=>g.hidden)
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
        if(saveFailed)return t("vaultWrite")
        if(api.state==="portBusy")return attemptedPort===options.port?t("portBusy").replace("%1",String(attemptedPort)):""
        if(!["idle","online"].includes(api.state))return t(api.state)
        if(api.connected && mode!=="proxy")return t("tunScope")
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
    Timer {
        id:addressExpiry
        interval:300000
        onTriggered:win.eraseAddresses()
    }
    function eraseAddresses(){
        revealIp=false
        baseline=""
        events=events.filter(e=>e.group!=="address")
    }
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
        if((key==="ipPolicy" && value===0) || (key==="manualNetwork" && value))eraseAddresses()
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
        if(group==="address" && detail)addressExpiry.restart()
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
        const txt=title.trim()
        for(let i=0;i+3<txt.length;i++){
            const a=txt.codePointAt(i)-127462,b=txt.codePointAt(i+2)-127462
            if(a>=0 && a<26 && b>=0 && b<26)return String.fromCharCode(a+65,b+65)
        }
        const match=txt.match(/^(?:\[([A-Z]{2})\]|([A-Z]{2})(?=\s|[-|·]))/)
        return match?(match[1]||match[2]):""
    }
    function cleanTitle(title){
        if(!flag(title))return title
        const clean=title.replace(/(?:\uD83C[\uDDE6-\uDDFF]){2}/g,"").replace(/^\s*\[[A-Z]{2}\]\s*/,"").trim()
        return clean||flag(title)
    }
    function reset(){
        if(locked || updating)return
        forget()
        prefs.theme="auto";prefs.language="auto";prefs.sync()
        const defaults={port:10808,appDays:1,appInstall:true,appNotify:true,appChecked:0,appAttempt:0,days:1,install:true,notify:true,lastCheck:0,lastAttempt:0,mode:"proxy",localDns:false,udp:false,localAuth:false,manualNetwork:false,mux:false,ip:0,motion:true,dense:false,showProtocol:true,sortNames:false,hideHost:true,onLaunch:false,hours:0,showLatency:true,ipPolicy:0,autoProbe:false,timeout:4}
        for(let key in defaults)options[key]=defaults[key]
        options.sync()
        clearLog();samples=[];totals=[];rates=[];started=0;seconds=0
        tab=1
    }

    property bool hasNodes:false
    property string previous:""
    readonly property string elapsed:String(Math.floor(seconds/3600)).padStart(2,"0")+":"+String(Math.floor(seconds/60)%60).padStart(2,"0")+":"+String(seconds%60).padStart(2,"0")
    function ms(v){return v===-1?"":v===-3?"…":v<0?"×":v+" ms"}
    function measure(group,confirmed){
        if(!canProbe)return
        if(group){
            if(!api.connected)api.probeGroup(group,options.timeout)
            return
        }
        if(api.connected){
            if(selected<0)return
            if(!confirmed && effectivePolicy===0){servers.askProbe();return}
            routeDelay=-3
            api.probe(selected,options.timeout)
            return
        }
        if(selected<0)return
        latency=-3
        api.probe(selected,options.timeout)
    }
    function choose(row,name,protocol,ms){
        selected=row
        server=name
        scheme=protocol
        latency=ms
        tab=compact?0:1
        if(!api.probingGroup && !options.manualNetwork && options.autoProbe && options.showLatency)measure()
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
    property var groups:[]
    property var collapsed:({})
    property string pendingId:""
    property string activeId:""
    property double serial:Date.now()
    property int revision:0
    property int routeDelay:-1
    property bool afterSetup:false
    readonly property bool canProbe:!api.busy && !api.ipBusy && hasNodes
    function source(id){return groups.find(g=>g.id===id)}
    function details(id){
        const epoch=revision
        return api.groupInfo(id)
    }
    function displayName(id){
        if(id==="local")return t("localProfiles")
        const item=source(id)
        return (item&&item.name)||details(id).title||t("subscription")
    }
    function toggleGroup(id){
        let flags=Object.assign({},collapsed)
        flags[id]=!flags[id]
        collapsed=flags
    }
    function activateGroup(id){
        const item=source(id)
        activeId=item?id:""
        activeUrl=item?item.url:""
        feedHidden=item?item.hidden:false
        name=item?item.name:""
    }
    function savedList(){
        return groups.filter(g=>g.save).map(g=>({id:g.id,url:g.url,name:g.name,hidden:g.hidden}))
    }
    function clearLegacy(){
        prefs.savedFeeds=""
        prefs.subscriptionUrl=""
        prefs.subscriptionName=""
        prefs.conceal=false
        prefs.sync()
    }
    function openVault(password){
        if(!vault || locked)return false
        if(vault.ready)return true
        if(vault.present){
            const data=vault.unlock(password)
            if(!data)return false
            restoreGroups(data)
            if(!options.manualNetwork && options.onLaunch)Qt.callLater(refreshNext)
        }else if(!vault.create(password,JSON.stringify(savedList())))return false
        clearLegacy()
        saveFailed=false
        return true
    }
    function lockVault(){
        if(locked || !vault || !vault.ready || saveFailed)return
        vault.lock()
        forget(true)
        clearLog()
        exportResult=""
    }
    function storeGroups(){
        const keep=savedList()
        if(vault && (vault.ready || vault.present)){
            if(!vault.ready)return
            saveFailed=!vault.save(JSON.stringify(keep))
            if(!saveFailed)clearLegacy()
            return
        }
        if(vault && keep.length && !legacyFeeds){saveFailed=true;return}
        prefs.savedFeeds=keep.length?JSON.stringify(keep):""
        prefs.subscriptionUrl=""
        prefs.subscriptionName=""
        prefs.conceal=false
        prefs.sync()
    }
    function restoreGroups(data){
        if(vaultLocked)return
        let saved=[]
        try{saved=JSON.parse(data||prefs.savedFeeds||"[]")}catch(e){}
        if(!Array.isArray(saved))saved=[]
        if(!data && !saved.length && prefs.subscriptionUrl)saved=[{id:"1",url:prefs.subscriptionUrl,name:prefs.subscriptionName,hidden:prefs.conceal}]
        let list=groups.slice()
        for(const entry of saved.slice(0,64)){
            if(!entry || typeof entry.url!=="string" || !api.subscriptionHost(entry.url))continue
            let id=String(entry.id)
            if(!/^[0-9]{1,14}$/.test(id))continue
            const same=list.find(g=>g.url===entry.url)
            if(same){same.save=true;continue}
            if(list.some(g=>g.id===id))id=String(++serial)
            serial=Math.max(serial,Number(id))
            list.push({id:id,url:entry.url,name:String(entry.name||"").slice(0,80),hidden:!!entry.hidden,
                       save:true,last:options.onLaunch?0:Date.now(),waiting:options.onLaunch})
        }
        groups=list
        if(!activeId && list.length)activateGroup(list[0].id)
    }
    function addFeed(item){
        const list=groups.slice()
        const i=list.findIndex(g=>g.id===item.id)
        if(i<0)list.push(item)
        else list[i]=item
        groups=list
        storeGroups()
    }
    function selectFirst(){
        const first=api.firstProfile()
        if(first.title){selected=first.row;server=first.title;scheme=first.protocol}
    }
    function removeItem(id,row){
        if(locked)return
        const old=selected
        let retain=old
        if(row>=0){
            if(!api.removeNode(row))return
            retain=old===row?-1:(old>row?old-1:old)
        }else{
            const first=api.groupInfo(id).first
            const size=api.groupInfo(id).count||0
            if(size && old>=first)retain=old>=first+size?old-size:-1
            api.removeGroup(id)
            if(id!=="local"){
                groups=groups.filter(g=>g.id!==id)
                storeGroups()
                if(id===activeId)activateGroup(groups.length?groups[0].id:"")
            }
        }
        revision++
        if(!details("local").count)localHidden=false
        hasNodes=api.nodeCount()>0
        if(retain>=0 && retain<api.nodeCount()){
            selected=retain
            latency=-1
        }else resetServer()
    }
    function fetch(url,save,aliasName,hidden,manual,format,group){
        if(locked)return
        pending=format==="subscription"?api.subscriptionUrl(url):""
        if(format==="subscription"&&!pending)return
        pendingName=aliasName.trim()
        pendingHidden=hidden
        remember=save && !!pending
        userLoad=manual
        if(!pending){
            pendingId=""
            api.importProfiles(url,format==="json")
            return
        }
        const same=groups.find(g=>g.url===pending)
        pendingId=group || (same?same.id:String(++serial))
        const item=source(pendingId)
        if(item){item.last=Date.now();item.waiting=false}
        api.fetchGroup(pending,pendingId,manual?-1:selected)
    }
    function refresh(id){
        const item=source(id||activeId)
        if(item)fetch(item.url,item.save,item.name,item.hidden,false,"subscription",item.id)
    }
    function refreshNext(){
        if(options.manualNetwork||locked||form.visible||api.probingGroup)return
        const now=Date.now()
        const due=groups.find(g=>g.waiting && options.onLaunch || options.hours>0 && now-g.last>=options.hours*3600000)
        if(due)refresh(due.id)
    }
    function resetServer(){selected=-1;server="";scheme="";latency=-1;routeDelay=-1;servers.clear()}
    function forget(preserve){
        if(locked)return
        api.forget()
        groups=[]
        collapsed=({})
        if(!preserve)storeGroups()
        activateGroup("")
        pending=""
        pendingName=""
        hasNodes=false
        localHidden=false
        revision++
        resetServer()
    }
    function requestSetup(){afterSetup=false;servers.askTun()}
    function action(){
        if(api.connected)api.disconnectCore()
        else if(api.ipBusy)return
        else if(selected<0 && !hasNodes && vaultLocked)openSettings("subscription")
        else if(selected<0 && !hasNodes){if(activeUrl)refresh();else openLink()}
        else if(selected<0){tab=1;servers.focusSearch()}
        else if(authConflict)openSettings("inbound")
        else if(!ready)openSettings("connection")
        else if(mode!=="proxy" && !api.tunReady()){afterSetup=true;servers.askTun()}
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
        attemptedPort=options.port
        api.startServer(selected,options.port,mode,{localAuth:options.localAuth,udp:options.udp,localDns:options.localDns,mux:options.mux,ip:["auto","IPv4","IPv6"][options.ip]})
    }
    function schedule(){
        if(options.manualNetwork || locked || form.visible)return
        const now=Date.now()
        refreshNext()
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
        if(!mobile)logoError=!api.desktopLogo(prefs.brandedLauncher)
        note("main","opened")
        api.sortNames(options.sortNames)
        restoreGroups()
        if(!options.manualNetwork && options.onLaunch)Qt.callLater(refreshNext)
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
        function onMeasured(row,ms){
            if(win.selected!==row)return
            if(win.api.connected)win.routeDelay=ms
            else win.latency=ms
        }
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
            if(s==="tunReady" && win.afterSetup){
                win.afterSetup=false
                Qt.callLater(win.action)
            }
            if(s==="idle" || s.startsWith("feed") || s==="networkError" || s==="empty")Qt.callLater(win.refreshNext)
            if(s!=="online" && s!=="starting")win.baseline=""
            if(s!==win.lastState){
                win.lastState=s
                win.note(["feedDenied","feedHtml","feedTls","feedLimited","loading","badUrl","badJson","badInput","networkError","empty","invalidVpn","amneziaFree","amneziaService","amneziaAwg","amneziaUnsupported","duplicate","tooMany"].includes(s)?"subscription":win.mode==="proxy"?"core":"tunnel",s==="portBusy"?win.t(s).replace("%1",String(options.port)):s)
                if(s==="online"){
                    win.routeDelay=-1;win.started=Date.now();win.samples=[];win.totals=[];win.rates=[]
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
                win.addFeed({id:win.pendingId,url:win.pending,name:win.pendingName,hidden:win.pendingHidden,
                             last:Date.now(),save:win.remember,waiting:false})
                if(win.userLoad || !win.activeId)win.activateGroup(win.pendingId)
                if(win.userLoad && win.collapsed[win.pendingId])win.toggleGroup(win.pendingId)
            }else{
                win.localHidden=win.localHidden||win.pendingHidden
                if(win.collapsed.local)win.toggleGroup("local")
            }
            win.revision++
            win.pending=""
            win.pendingName=""
            win.resetServer()
            win.selectFirst()
            win.note("subscription","loaded")
            if(win.userLoad)win.tab=1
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
