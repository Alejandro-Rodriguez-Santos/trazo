import QtQuick
import QtQuick.Controls

Item {
    id: hoverLayer
    required property var document
    required property int page
    required property size paperSize
    property point offset: Qt.point(0,0)
    property bool suppressed: false
    property var activeNote: null
    property point anchor: Qt.point(0,0)
    readonly property var notes: {
        const revision=document.revision
        return visible ? document.stickyNotes(page, true) : []
    }
    function dismiss() {
        if(showDelay)showDelay.stop()
        if(hideDelay)hideDelay.stop()
        if(card)card.close()
        activeNote=null
    }
    onSuppressedChanged: if(suppressed) dismiss()
    onVisibleChanged: if(!visible) dismiss()
    onOffsetChanged: dismiss()
    onNotesChanged: dismiss()
    Repeater {
        model:hoverLayer.notes
        Item {
            id: icon
            required property var modelData
            readonly property rect bounds:modelData&&modelData.rect?modelData.rect:Qt.rect(0,0,0,0)
            readonly property bool highlight: !!modelData.highlight
            readonly property real markerSize: 13
            readonly property real rightEdge:(bounds.x+bounds.width)*hoverLayer.paperSize.width
            readonly property bool besideRight:rightEdge+3+markerSize<=hoverLayer.paperSize.width
            readonly property bool besideLeft:bounds.x*hoverLayer.paperSize.width>=markerSize+3
            objectName: highlight ? "highlightCommentMarker" : ""
            x:(highlight && besideRight ? rightEdge+3 :
               highlight && besideLeft ? bounds.x*hoverLayer.paperSize.width-markerSize-3 :
               bounds.x*hoverLayer.paperSize.width)-hoverLayer.offset.x
            y:(highlight && !besideRight && !besideLeft ?
               (bounds.y*hoverLayer.paperSize.height>=markerSize+3 ?
                bounds.y*hoverLayer.paperSize.height-markerSize-3 :
                (bounds.y+bounds.height)*hoverLayer.paperSize.height+3) :
               bounds.y*hoverLayer.paperSize.height)-hoverLayer.offset.y
            width:highlight?markerSize:Math.max(16,bounds.width*hoverLayer.paperSize.width)
            height:highlight?markerSize:Math.max(16,bounds.height*hoverLayer.paperSize.height)
            function track(over, source) {
                if (over) {
                    hideDelay.stop()
                    hoverLayer.activeNote=modelData
                    hoverLayer.anchor=source.mapToItem(hoverLayer,0,source.height)
                    if (!card.opened) showDelay.restart()
                } else if (hoverLayer.activeNote && hoverLayer.activeNote.id===modelData.id) {
                    hideDelay.restart()
                }
            }
            Repeater {
                model:icon.modelData.lines || []
                Item {
                    id:line
                    required property rect modelData
                    x:modelData.x*hoverLayer.paperSize.width-hoverLayer.offset.x-icon.x
                    y:modelData.y*hoverLayer.paperSize.height-hoverLayer.offset.y-icon.y
                    width:modelData.width*hoverLayer.paperSize.width
                    height:modelData.height*hoverLayer.paperSize.height
                    HoverHandler {
                        enabled:!hoverLayer.suppressed
                        onHoveredChanged:icon.track(hovered,line)
                    }
                }
            }
            Rectangle {
                anchors.fill:parent
                visible:icon.highlight && icon.markerSize>0
                radius:width*.2
                color:"#fff1ac"
                border.color:"#705017"
                border.width:width*.16
                Rectangle {
                    anchors.centerIn:parent
                    width:parent.width*.45
                    height:parent.height*.14
                    color:"#705017"
                }
            }
            HoverHandler {
                enabled:!hoverLayer.suppressed
                onHoveredChanged:icon.track(hovered,icon)
            }
        }
    }
    Timer {id:showDelay;interval:160;onTriggered:if(hoverLayer.activeNote&&!hoverLayer.suppressed)card.open()}
    Timer {id:hideDelay;interval:180;onTriggered:if(!cardHover.hovered)hoverLayer.dismiss()}
    Popup {
        id:card
        objectName:"stickyHoverPreview"
        popupType:Popup.Item
        x:Math.max(0,Math.min(hoverLayer.width-width,hoverLayer.anchor.x))
        y:Math.max(0,Math.min(hoverLayer.height-height,hoverLayer.anchor.y+6))
        width:Math.min(330,Math.max(220,hoverLayer.width-24))
        height:Math.min(420,Math.max(56,body.implicitHeight+24))
        padding:12
        focus:false
        enter:Transition {}
        exit:Transition {}
        closePolicy:Popup.CloseOnEscape|Popup.CloseOnPressOutside
        background:Rectangle{color:"#fff1ac";border.color:"#d6b75c";radius:7}
        HoverHandler {id:cardHover;onHoveredChanged:if(hovered)hideDelay.stop();else hideDelay.restart()}
        ScrollView {
            anchors.fill:parent
            clip:true
            contentWidth:availableWidth
            Text {
                id:body
                objectName:"stickyHoverText"
                width:parent.width
                text:hoverLayer.document.noteHtml(hoverLayer.activeNote?hoverLayer.activeNote.text:"")
                textFormat:Text.RichText
                wrapMode:Text.WordWrap
                font.family:"Nimbus Sans"
                font.pixelSize:15
                color:"#302c1e"
            }
        }
    }
}
