import QtQuick

Canvas {
    id: landscape
    required property var app
    property bool night: app.dark
    property bool live: app.api.connected
    onNightChanged:requestPaint()
    onLiveChanged:requestPaint()
    onWidthChanged:requestPaint()
    onHeightChanged:requestPaint()
    onPaint: {
        const c=getContext("2d")
        c.reset()
        c.scale(width/540,height/206)
        const paper=night?"#192825":"#e0eae4"
        c.fillStyle=paper
        c.fillRect(0,0,540,206)
        const colors=night?["#2e4641","#396458","#244b42","#142f2b"]:["#b6d2c8","#759e90","#48786b","#234f47"]
        const sun=night?"#e6bf78":"#d38b38"
        function circle(x,y,r,fill){
            c.beginPath()
            c.arc(x,y,r,0,Math.PI*2)
            c.fillStyle=fill
            c.fill()
        }
        circle(385,69,32,sun)
        c.fillStyle=paper
        for(let i=0;i<8;i++)c.fillRect(348,70+i*4,74,1+i*.24)
        function rand(x){let a=Math.sin(x*41.51+23)*41457;return a-Math.floor(a)}
        function noise(x){let f=x-Math.floor(x);return (1-f)*rand(Math.floor(x))+f*rand(Math.floor(x)+1)-.5}
        const ridges=[
            [92,76,101,67,78,43,76,52,84,93,71,91,64],
            [112,98,118,101,91,68,88,102,94,83,99,81,73],
            [113,104,86,59,90,111,118,131,116,132,108,115,98],
            [146,158,143,136,157,150,163,148,133,117,131,100,97]]
        function level(x,k){
            let t=x/45,n=Math.floor(t),a=ridges[k]
            return a[n]+((a[n+1]||a[n])-a[n])*(t-n)+noise(x/14+k*7)*12+noise(x/4+k*83)*6+noise(x+k*52)*3
        }
        for(let k=0;k<4;k++){
            c.fillStyle=colors[k]
            c.beginPath()
            c.moveTo(0,206)
            for(let x=0;x<=540;x++)c.lineTo(x,level(x,k))
            c.lineTo(540,206)
            c.closePath()
            c.fill()
            if(k===1||k===2){
                c.strokeStyle=night?"#90bdaa":"#e5f1e6"
                c.globalAlpha=.35
                c.lineWidth=.85
                c.beginPath()
                for(let x=1;x<540;x+=2){
                    const y=level(x,k)
                    const len=Math.max(0,level(Math.max(0,x-18),k)-y+7)*(.3+rand(x))
                    c.moveTo(x,y)
                    c.lineTo(x-len*.66,y+len)
                }
                c.stroke()
                c.globalAlpha=1
            }
            if(k===3){
                for(let x=0;x<540;x+=2){
                    let h=(4+23*rand(x+6))*(.4+Math.abs(x-270)/410)
                    let y=level(x,3)+4
                    c.beginPath()
                    c.moveTo(x-h*.2,y)
                    c.lineTo(x,y-h)
                    c.lineTo(x+h*.2,y)
                    c.fill()
                }
            }
        }
        c.strokeStyle=night?"#e7e5cb":"#203b36"
        c.lineWidth=1.4
        c.beginPath()
        c.moveTo(130,65);c.lineTo(135,28);c.lineTo(140,67)
        c.moveTo(133,46);c.lineTo(138,54);c.lineTo(131,60)
        c.stroke()
        circle(135,27,3,live?"#49e5ab":sun)
        for(let i=1;i<=3;i++){
            c.strokeStyle=live?app.accent:app.sub
            c.globalAlpha=.9-i*.17
            c.beginPath()
            c.arc(135,27,i*7,-.85,.85)
            c.stroke()
            c.beginPath()
            c.arc(135,27,i*7,Math.PI-.85,Math.PI+.85)
            c.stroke()
        }
        c.globalAlpha=1
    }
}
