import QtQuick

FrameAnimation {
    id: motion
    property point velocity: Qt.point(0,0)
    signal moved(point delta)
    function coast(value) {
        velocity=value
        running=Math.hypot(value.x,value.y)>80
    }
    onTriggered: {
        const dt=Math.min(frameTime,.05)
        const decay=Math.exp(-8*dt)
        moved(Qt.point(velocity.x*(1-decay)/8,velocity.y*(1-decay)/8))
        velocity=Qt.point(velocity.x*decay,velocity.y*decay)
        if(Math.hypot(velocity.x,velocity.y)<12)running=false
    }
}
