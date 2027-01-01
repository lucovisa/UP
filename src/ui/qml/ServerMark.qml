import QtQuick
Item {
    id:mark
    required property var app
    property string title
    property string flag:app.flag(title)
    implicitWidth:21
    implicitHeight:21
    Rectangle {anchors.fill:parent;radius:width/2;color:mark.app.layer}
    NavIcon {anchors.fill:parent;shape:"servers";pen:mark.app.sub;visible:mark.flag===""}
    Canvas {
        anchors.fill:parent
        visible:!!mark.flag
        property string key:mark.flag
        onKeyChanged:requestPaint()
        onPaint:{
            const c=getContext("2d")
            c.reset()
            c.beginPath();c.arc(width/2,height/2,width/2,0,6.284);c.clip()
            let flags={"NL":["#ac2033","white","#194692"],"RU":["white","#2047a2","#cf3230"],"DE":["#111","#cb2727","#eec341"],"FR":["#173892","#fff","#d12b37"],"IT":["#119655","white","#cf2424"],"UA":["#0b62ae","#ffdb37"],"PL":["white","#df1644"],"AT":["#db142e","white","#db142e"],"JP":["white"],"SE":["#096298"],"FI":["white"],"NO":["#bc1e35"],"US":["#bf3036","white","#bf3036","white","#bf3036","white","#bf3036","white","#bf3036","white","#bf3036","white","#bf3036"]}
            let colors=flags[key]
            if(!colors)return
            for(let i=0;i<colors.length;i++){
                c.fillStyle=colors[i]
                if(key==="FR"||key==="IT")c.fillRect(width*i/3,0,width/3+1,height)
                else c.fillRect(0,height*i/colors.length,width,height/colors.length+1)
            }
            if(key==="JP"){c.fillStyle="#bc002d";c.beginPath();c.arc(width/2,height/2,width*.27,0,6.29);c.fill()}
            if(key==="US"){c.fillStyle="#24376b";c.fillRect(0,0,width*.5,height*.53)}
            if(["SE","FI","NO"].includes(key)){
                c.fillStyle=key==="SE"?"#fbd332":key==="NO"?"white":"#254b98"
                c.fillRect(0,height*.4,width,height*.2);c.fillRect(width*.3,0,width*.2,height)
                if(key==="NO"){c.fillStyle="#14294c";c.fillRect(0,height*.45,width,height*.1);c.fillRect(width*.35,0,width*.1,height)}
            }
        }
    }
}
