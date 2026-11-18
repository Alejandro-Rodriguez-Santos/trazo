import QtQuick
import Trazo 1.0

ListView {
    id: view
    objectName:"referenceViewport"
    required property var document
    property string documentPath: document.path
    property int focusPage: 0
    property real zoom: 1
    property real scrollSpeed: 3
    property bool positioning: true
    property bool active: true
    property var gestureAnchor: null
    readonly property bool localDocument: documentPath===document.path
    readonly property real paperWidth: Math.max(200,width-24)*zoom
    signal closeRequested()
    signal viewMoved(int page, real y, real scale)
    model:active?(localDocument?document.pageCount:1):0
    onActiveChanged:positioning=true
    spacing:12
    clip:true
    focus:true
    boundsBehavior:Flickable.StopAtBounds
    flickableDirection:Flickable.HorizontalAndVerticalFlick
    acceptedButtons:Qt.LeftButton|Qt.MiddleButton
    contentWidth:Math.max(width,paperWidth+24)

    function clampScroll(x,y) {
        contentX=Math.max(0,Math.min(Math.max(0,contentWidth-width),x))
        contentY=Math.max(originY,Math.min(originY+Math.max(0,contentHeight-height),y))
    }
    function focusTarget(page,bounds) {
        positioning=true
        focusPage=page
        const size=localDocument?document.pageSizeAt(page):Qt.size(595,842)
        const fit=Math.min((width-24)/(size.width*bounds.width),(height-24)/(size.height*bounds.height))
        zoom=Math.max(.25,Math.min(12,fit*size.width/Math.max(1,width-24)))
        forceLayout()
        positionViewAtIndex(localDocument?page:0,ListView.Beginning)
        forceLayout()
        Qt.callLater(function(){
            const item=view.itemAtIndex(view.localDocument?page:0)
            if(item) view.clampScroll(item.paperLeft+(bounds.x+bounds.width/2)*item.paperWidth-view.width/2,
                                     item.y+(bounds.y+bounds.height/2)*item.paperHeight-view.height/2)
            view.positioning=false
            view.forceActiveFocus()
        })
    }
    function capture(point) {
        forceLayout()
        let index=indexAt(contentX+point.x,contentY+point.y)
        if(index<0)index=localDocument?focusPage:0
        const item=itemAtIndex(index)
        return item ? {index:index,x:(contentX+point.x-item.paperLeft)/item.paperWidth,
            y:(contentY+point.y-item.y)/item.paperHeight,px:point.x,py:point.y} : null
    }
    function zoomAt(value,anchor) {
        if(!anchor)return
        positioning=true
        cancelFlick()
        zoom=Math.max(.25,Math.min(12,value))
        forceLayout()
        const item=itemAtIndex(anchor.index)
        if(item)clampScroll(item.paperLeft+anchor.x*item.paperWidth-anchor.px,
                           item.y+anchor.y*item.paperHeight-anchor.py)
        positioning=false
    }
    function reportPosition() {
        if(positioning)return
        const index=indexAt(contentX+1,contentY+height/2)
        const item=itemAtIndex(index)
        if(item) viewMoved(item.logicalPage,(contentY+height/2-item.y)/item.paperHeight,zoom)
    }
    onContentYChanged:reportPosition()
    Keys.onPressed:function(event) {
        let dx=0,dy=0
        if(event.text==="+"||event.text==="="||event.text==="-") {
            zoomAt(zoom*(event.text==="-"?1/1.15:1.15),capture(Qt.point(width/2,height/2)))
            event.accepted=true
            return
        }
        if(event.key===Qt.Key_Escape||event.key===Qt.Key_F12){closeRequested();event.accepted=true;return}
        if(event.key===Qt.Key_Left||event.text==="h")dx=-60
        if(event.key===Qt.Key_Right||event.text==="l")dx=60
        if(event.key===Qt.Key_Up||event.text==="k")dy=-60
        if(event.key===Qt.Key_Down||event.text==="j")dy=60
        if(event.key===Qt.Key_Space||event.key===Qt.Key_PageDown)dy=height*.85
        if(event.key===Qt.Key_PageUp)dy=-height*.85
        if(dx||dy){clampScroll(contentX+dx,contentY+dy);event.accepted=true}
    }
    onDraggingChanged:if(dragging)coasting.running=false
    KineticScroll {
        id:coasting
        onMoved:function(delta){view.clampScroll(view.contentX+delta.x,view.contentY+delta.y)}
    }
    TrackpadInput {
        surface:view
        enabled:view.visible
        onScrollStarted:{coasting.running=false;view.cancelFlick()}
        onScrollEnded:function(velocity){coasting.coast(Qt.point(velocity.x*view.scrollSpeed,velocity.y*view.scrollSpeed))}
        onZoomStarted:function(point){view.gestureAnchor=view.capture(point)}
        onZoomed:function(factor,point){view.zoomAt(view.zoom*factor,view.gestureAnchor)}
        onZoomEnded:view.gestureAnchor=null
        onScrolled:function(delta,precise){const gain=precise?view.scrollSpeed:1;view.clampScroll(view.contentX+delta.x*gain,view.contentY+delta.y*gain)}
    }
    PinchHandler {
        target:null
        acceptedDevices:PointerDevice.TouchScreen
        property real initial:1
        onActiveChanged: {
            if(active){initial=view.zoom;view.gestureAnchor=view.capture(centroid.position)}
            else view.gestureAnchor=null
        }
        onActiveScaleChanged:if(active)view.zoomAt(initial*Math.pow(activeScale,.5),view.gestureAnchor)
    }
    delegate:Item {
        id:paper
        required property int index
        objectName:"referencePaper_"+logicalPage
        readonly property int logicalPage:view.localDocument?index:view.focusPage
        readonly property real paperWidth:view.paperWidth
        readonly property var pageSize:view.localDocument?document.pageSizeAt(index):
            pageImage.implicitWidth>0?Qt.size(pageImage.implicitWidth,pageImage.implicitHeight):Qt.size(595,842)
        readonly property real paperHeight:paperWidth*pageSize.height/pageSize.width
        readonly property real paperLeft:Math.max(12,(width-paperWidth)/2)
        readonly property bool nearView:y+height>view.contentY-192&&y<view.contentY+view.height+192
        width:view.contentWidth
        height:paperHeight
        Rectangle{x:paper.paperLeft;width:paper.paperWidth;height:paper.paperHeight;color:"white"}
        Item {
            id:region
            readonly property real cropWidth:Math.min(paper.paperWidth,view.width+384)
            readonly property real cropHeight:Math.min(paper.paperHeight,view.height+384)
            function start(value,limit){return Math.max(0,Math.min(limit,Math.floor((value-128)/192)*192))}
            readonly property rect requested:Qt.rect(
                start(view.contentX-paper.paperLeft,paper.paperWidth-cropWidth)/paper.paperWidth,
                start(view.contentY-paper.y,paper.paperHeight-cropHeight)/paper.paperHeight,
                cropWidth/paper.paperWidth,cropHeight/paper.paperHeight)
            property rect shown:Qt.rect(0,0,1,1)
            x:paper.paperLeft+shown.x*paper.paperWidth
            y:shown.y*paper.paperHeight
            width:shown.width*paper.paperWidth
            height:shown.height*paper.paperHeight
            Image {
                id:pageImage
                objectName:paper.logicalPage===view.focusPage?"referenceImage":""
                anchors.fill:parent
                asynchronous:true
                retainWhileLoading:true
                cache:false
                source:view.active&&view.documentPath&&paper.nearView ? (view.localDocument ?
                    "image://pdfpreview/crop/"+paper.logicalPage+"/"+region.requested.x+"/"+region.requested.y+"/"+region.requested.width+"/"+region.requested.height+"/"+document.revision :
                    "image://pdfpreview/ext/"+document.previewToken(view.documentPath)+"/"+paper.logicalPage+"/"+document.revision) : ""
                sourceSize.width:Math.min(4096,Math.max(1,Math.round((view.localDocument?region.cropWidth:paper.paperWidth)*(view.Window.window?view.Window.window.devicePixelRatio:1))))
                onStatusChanged:if(status===Image.Ready)region.shown=view.localDocument?region.requested:Qt.rect(0,0,1,1)
            }
        }
        StickyNoteHover {
            x:paper.paperLeft
            width:paper.paperWidth
            height:paper.paperHeight
            visible:paper.nearView&&view.localDocument
            document:view.document
            page:paper.logicalPage
            paperSize:Qt.size(paper.paperWidth,paper.paperHeight)
            suppressed:document.inlineState.page!==undefined
        }
    }
}
