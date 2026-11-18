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
        return visible && !suppressed ? document.stickyNotes(page) : []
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
    Repeater {
        model:hoverLayer.notes
        Item {
            id: icon
            required property var modelData
            readonly property rect bounds:modelData&&modelData.rect?modelData.rect:Qt.rect(0,0,0,0)
            x:bounds.x*hoverLayer.paperSize.width-hoverLayer.offset.x
            y:bounds.y*hoverLayer.paperSize.height-hoverLayer.offset.y
            width:Math.max(16,bounds.width*hoverLayer.paperSize.width)
            height:Math.max(16,bounds.height*hoverLayer.paperSize.height)
            HoverHandler {
                onHoveredChanged: {
                    if(hovered) {
                        hideDelay.stop()
                        hoverLayer.activeNote=icon.modelData
                        hoverLayer.anchor=Qt.point(icon.x,icon.y+icon.height)
                        showDelay.restart()
                    } else {showDelay.stop();hideDelay.restart()}
                }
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
