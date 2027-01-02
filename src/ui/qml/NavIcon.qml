import QtQuick

Canvas {
    property string shape
    property color pen
    implicitWidth:21
    implicitHeight:21
    onShapeChanged:requestPaint()
    onPenChanged:requestPaint()
    onPaint:{
        let c=getContext("2d")
        c.reset()
        c.scale(width/24,height/24)
        c.strokeStyle=pen
        c.fillStyle=pen
        c.lineWidth=1.35
        c.lineCap="round"
        c.lineJoin="round"
        function line(a){
            c.beginPath()
            c.moveTo(a[0],a[1])
            for(let i=2;i<a.length;i+=2)c.lineTo(a[i],a[i+1])
            c.stroke()
        }
        function circle(x,y,r){c.beginPath();c.arc(x,y,r,0,6.284);c.stroke()}
        function square(){c.beginPath();c.roundedRect(2.5,2.5,19,19,5,5);c.stroke()}
        switch(shape){
        case "home":line([3,12,21,12]);line([12,4,21,12,12,20]);break
        case "back":line([2,12,21,12]);line([11,4,2,12,11,20]);break
        case "add":square();line([9,12,15,12]);line([12,9,12,15]);break
        case "servers":
            circle(12,12,9)
            c.beginPath();c.ellipse(8,3,8,18);c.stroke()
            line([4,9,20,9]);line([4,15,20,15]);break
        case "settings":
            c.translate(12,12)
            c.beginPath()
            for(let i=0;i<32;i++){
                let a=i*Math.PI/16,r=i%4<2?10:7.7
                c.lineTo(r*Math.cos(a),r*Math.sin(a))
            }
            c.closePath();c.stroke();circle(0,0,3.8);break
        case "stats":square();line([5,14,8,14,10,9,13,16,15,12,19,12]);break
        case "logs":line([4,11,4,20,6,22,19,22,21,20,21,6,19,4,16,4]);line([6,3,3,6,6,9]);line([10,3,13,6,10,9]);break
        case "about":
            c.beginPath();c.arc(12,12,9.5,0,6.29);c.fill()
            c.globalCompositeOperation="destination-out"
            c.fillRect(11,10,2,7);c.fillRect(11,6,2,2);break
        case "power":
            c.lineWidth=2.1
            c.beginPath();c.arc(12,13,8,-.98,4.12);c.stroke()
            line([12,2,12,12]);break
        case "ping":
            c.beginPath();c.arc(12,13,9,2.5,6.92);c.stroke();line([11,14,17,8]);break
        case "remove":line([4,6,20,6]);line([9,6,9,3,15,3,15,6]);line([6,6,7,21,17,21,18,6]);line([10,10,10,17]);line([14,10,14,17]);break
        case "refresh":
            c.beginPath();c.arc(12,12,8,-2.8,-.34);c.stroke()
            c.beginPath();c.arc(12,12,8,.35,2.8);c.stroke()
            line([19,4,20,10,14,9]);line([5,20,4,14,10,15]);break
        case "more":for(let i=5;i<21;i+=7)circle(i,12,.8);break
        case "search":circle(10,10,8);line([16,16,22,22]);break
        case "next":line([10,6,16,12,10,18]);break
        case "close":line([3,3,21,21]);line([3,21,21,3]);break
        }
    }
}
