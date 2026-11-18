import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

FocusScope {
    id: editor
    objectName: "placedTextEditor"
    required property var editorBackend
    required property var state
    required property real pageWidth
    required property real pageHeight
    required property real pagePointWidth
    required property point offset
    property bool active: state.page !== undefined
    property bool initializing: false
    property bool holdFocus: false
    property bool pdfTextHidden: false
    required property var colors
    signal sizeEdited(real size)
    signal colorEdited(color value)
    property var initializedSession: null
    property bool sticky: state.sticky || false
    property bool editingNote: true
    property bool autoFit: true
    property rect documentRect: state.rect || Qt.rect(0,0,.4,.1)
    property real fontPoints: state.size || 15
    property color ink: state.color || "#161b25"
    readonly property string pdfFont: (state.font || "Helv").toLowerCase()
    readonly property string fontFamily: pdfFont.startsWith("cour") ? "Nimbus Mono PS"
                                        : (pdfFont.startsWith("ti") ? "Nimbus Roman" : "Nimbus Sans")
    property real scale: pageWidth/pagePointWidth
    visible: active
    x: sticky ? Math.max(0,Math.min(parent.width-width,documentRect.x*pageWidth-offset.x)) : documentRect.x*pageWidth-offset.x
    y: sticky ? Math.max(0,Math.min(parent.height-height,documentRect.y*pageHeight-offset.y+28*scale)) : documentRect.y*pageHeight-offset.y
    width: sticky ? Math.min(340,Math.max(250,pageWidth*.28)) : documentRect.width*pageWidth
    height: sticky ? Math.min(460,Math.max(170,(editingNote?input.contentHeight:notePreview.implicitHeight)+52)) : Math.max(state.existing && !autoFit ? documentRect.height*pageHeight : 0,input.contentHeight+4*scale)
    z: 10

    function sync() {
        if (!active) return
        if (initializedSession === state.session) {
            ink = state.color || "#161b25"
            return
        }
        const session = state.session
        initializedSession = session
        initializing = true
        documentRect = state.rect
        autoFit = state.autoFit || false
        fontPoints = state.size || 15
        ink = state.color || "#161b25"
        input.text = state.text || ""
        editingNote = true
        Qt.callLater(function() {
            if (!active || session !== state.session) return
            initializing = false
            if (!state.existing) fitToText()
            if (editingNote) { input.forceActiveFocus(); input.cursorPosition=input.length }
            else editor.forceActiveFocus()
        })
    }
    function fitToText() {
        if (sticky || !autoFit || initializing) return
        const available = (1-documentRect.x)*pageWidth
        const fitted = Math.min(available,Math.max((fontPoints*.6+8)*scale,naturalText.implicitWidth+8*scale))
        documentRect = Qt.rect(documentRect.x,documentRect.y,fitted/pageWidth,documentRect.height)
    }
    Text {
        id: naturalText
        visible: false
        text: input.text
        textFormat: Text.PlainText
        font: input.font
        onImplicitWidthChanged: editor.fitToText()
    }
    function focusInput() {
        if (editingNote) input.forceActiveFocus()
        else editor.forceActiveFocus()
    }
    function setColor(value) {
        ink = value
        editorBackend.recolorInline(value)
    }
    function updatePreview() {
        if (!active || initializing) return
        const rect = sticky ? documentRect : Qt.rect(documentRect.x,documentRect.y,documentRect.width,height/pageHeight)
        editorBackend.updateInline(input.text,rect,ink,fontPoints,autoFit)
    }
    function commit() {
        if (!active || initializing) return
        if (preview.running) {
            preview.stop()
            updatePreview()
        }
        editorBackend.finishInline(true)
    }
    function setSize(value) {
        if (!isFinite(value) || value < 2 || value > 144 || value === fontPoints) return
        fontPoints = value
        fitToText()
        preview.stop()
        updatePreview()
    }
    function changeSize(value) {
        setSize(value)
        sizeEdited(fontPoints)
    }
    onStateChanged: Qt.callLater(sync)
    onActiveChanged: {
        if (active) Qt.callLater(sync)
        else textColors.close()
    }
    onActiveFocusChanged: if (!activeFocus && active && !initializing) {
        const session = initializedSession
        Qt.callLater(function() {
            if (!activeFocus && !holdFocus && !textColors.visible && session === initializedSession) commit()
        })
    }
    Component.onCompleted: sync()
    Keys.onEscapePressed: function(event) {
        if (textColors.visible && !(event.modifiers & Qt.ControlModifier)) {
            textColors.close()
            editor.focusInput()
        } else if (event.modifiers & Qt.ControlModifier) {
            preview.stop()
            editorBackend.finishInline(false)
        } else commit()
        event.accepted = true
    }
    Rectangle {
        anchors.fill: parent
        color: editor.sticky ? "#fff1ac" : (editor.pdfTextHidden ? editor.state.background || "transparent" : "transparent")
        radius: editor.sticky ? 8 : 0
        border.width: 1
        border.color: editor.sticky ? "#e1bc51" : "#4c8de8"
    }
    Flickable {
        anchors.fill: parent
        anchors.topMargin: editor.sticky ? 36 : 0
        anchors.margins: editor.sticky ? 12 : 0
        contentHeight: editor.sticky ? Math.max(input.height,notePreview.height) : height
        interactive: editor.sticky
        clip: editor.sticky
        TextEdit {
            id: input
            objectName: "inlineTextInput"
            visible: !editor.sticky || editor.editingNote
            x: editor.sticky ? 0 : 3*editor.scale
            y: editor.sticky ? 0 : 2*editor.scale
            width: Math.max(1,parent.width-2*x)
            height: Math.max(font.pixelSize*1.4,contentHeight)
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            horizontalAlignment: editor.state.alignment === 1 ? TextEdit.AlignHCenter
                                 : (editor.state.alignment === 2 ? TextEdit.AlignRight : TextEdit.AlignLeft)
            selectByMouse: true
            color: editor.sticky ? "#302c1e" : (!editor.state.existing || editor.pdfTextHidden ? editor.ink : "transparent")
            selectedTextColor: color
            selectionColor: "#604488dd"
            font.family: editor.sticky ? "Nimbus Sans" : editor.fontFamily
            font.bold: !editor.sticky && (editor.pdfFont.endsWith("bo") || editor.pdfFont.includes("bold"))
            font.italic: !editor.sticky && (editor.pdfFont.endsWith("it") || editor.pdfFont.endsWith("ob") ||
                                          editor.pdfFont.endsWith("bi") || editor.pdfFont.includes("italic") ||
                                          editor.pdfFont.includes("oblique"))
            font.pixelSize: Math.max(1,Math.round(editor.fontPoints*(editor.sticky?1:editor.scale)))
            cursorDelegate: Rectangle { width: 1.5; color: "#2864dc" }
            onTextChanged: if (editor.active && !editor.initializing) {editor.fitToText();preview.restart()}
            Keys.onPressed: function(event) {
                if ((event.modifiers & Qt.ControlModifier) && (event.key===Qt.Key_Return || event.key===Qt.Key_Enter)) {
                    editor.commit()
                    event.accepted = true
                }
            }
        }
        Text {
            id: notePreview
            objectName: "noteMarkdownPreview"
            visible: editor.sticky && !editor.editingNote
            width: parent.width
            text: editor.editorBackend.noteHtml(input.text)
            textFormat: Text.RichText
            wrapMode: Text.WordWrap
            font.family: "Nimbus Sans"
            font.pixelSize: 15
            color: "#302c1e"
            MouseArea { anchors.fill: parent; onDoubleClicked: {editor.editingNote=true; input.forceActiveFocus()} }
        }
    }
    Timer { id: preview; interval: 25; onTriggered: editor.updatePreview() }
    Label { visible: editor.sticky; text: qsTr("Note"); x:14; y:10; font.pixelSize:11; font.bold:true; color:"#75622d" }
    Row {
        visible: editor.sticky
        anchors.top: parent.top
        anchors.right: parent.right
        ToolButton {
            width: 90; height: 32
            text: editor.editingNote ? qsTr("Preview") : qsTr("Edit")
            contentItem: Text {text:parent.text;color:"#75622d";font.pixelSize:12;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter}
            onClicked: {
                editor.updatePreview()
                editor.editingNote = !editor.editingNote
                if (editor.editingNote) input.forceActiveFocus()
            }
        }
        ToolButton { text:"×"; width:30; height:32; onClicked:editor.commit(); contentItem:Text{text:parent.text;color:"#75622d";horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter} }
    }
    Rectangle {
        id: textToolbar
        visible: !editor.sticky
        x: Math.max(-editor.x, Math.min(0, editor.parent.width - editor.x - width))
        y: editor.documentRect.y * editor.pageHeight < height + 6 ? editor.height + 6 : -height - 6
        width: sizeRow.implicitWidth + 12
        height: 38
        radius: 10
        color: "#252b34"
        border.color: "#465260"

        RowLayout {
            id: sizeRow
            anchors.centerIn: parent
            spacing: 4

            ToolButton {
                objectName: "decreaseTextSize"
                text: "−"
                implicitWidth: 28
                implicitHeight: 28
                focusPolicy: Qt.TabFocus
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Decrease text size")
                onClicked: {
                    editor.changeSize(Math.max(2, editor.fontPoints - 1))
                    editor.focusInput()
                }
            }
            TextField {
                objectName: "textSizeEditor"
                Layout.preferredWidth: 44
                implicitHeight: 28
                padding: 4
                horizontalAlignment: TextInput.AlignHCenter
                background: Rectangle {
                    color: "#171c24"
                    radius: 5
                    border.color: parent.activeFocus ? "#4c8de8" : "#465260"
                }
                text: editor.fontPoints.toString()
                selectByMouse: true
                validator: DoubleValidator { bottom: 2; top: 144; decimals: 1; locale: "C" }
                onTextEdited: if (acceptableInput) editor.changeSize(Number(text))
                onAccepted: editor.focusInput()
                onActiveFocusChanged: if (!activeFocus) text = Qt.binding(() => editor.fontPoints.toString())
            }
            Label { text: "pt"; color: "#aeb8c8"; font.pixelSize: 11 }
            ToolButton {
                objectName: "increaseTextSize"
                text: "+"
                implicitWidth: 28
                implicitHeight: 28
                focusPolicy: Qt.TabFocus
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Increase text size")
                onClicked: {
                    editor.changeSize(Math.min(144, editor.fontPoints + 1))
                    editor.focusInput()
                }
            }
            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 20
                color: "#465260"
            }
            ToolButton {
                id: textColorButton
                objectName: "textColorButton"
                implicitWidth: 30
                implicitHeight: 28
                focusPolicy: Qt.TabFocus
                Accessible.name: qsTr("Text color")
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Text color")
                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: 18; height: 18; radius: 9
                        color: editor.ink
                        border.color: "#aeb8c8"
                    }
                }
                onClicked: {
                    if (textColors.visible) textColors.close()
                    else textColors.open()
                    editor.focusInput()
                }
            }
        }

        Popup {
            id: textColors
            objectName: "textColorPalette"
            parent: textToolbar
            x: textToolbar.width - width
            y: textToolbar.y < 0 ? -height - 4 : textToolbar.height + 4
            padding: 6
            focus: false
            closePolicy: Popup.CloseOnPressOutsideParent
            background: Rectangle {
                color: "#252b34"
                radius: 10
                border.color: "#465260"
            }
            contentItem: Row {
                spacing: 4
                Repeater {
                    model: editor.colors
                    ToolButton {
                        required property color modelData
                        objectName: "textSwatch_" + modelData.toString()
                        width: 24
                        height: 26
                        focusPolicy: Qt.NoFocus
                        Accessible.name: modelData.toString()
                        contentItem: Item {
                            Rectangle {
                                anchors.centerIn: parent
                                width: 18; height: 18; radius: 9
                                color: modelData
                                border.width: editor.ink === modelData ? 2 : 1
                                border.color: editor.ink === modelData ? "white" : "#aeb8c8"
                            }
                        }
                        onClicked: {
                            editor.setColor(modelData)
                            editor.colorEdited(modelData)
                            textColors.close()
                            editor.focusInput()
                        }
                    }
                }
            }
        }
    }
    Rectangle {
        visible: !editor.sticky
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width:9; height:9; color:"#4c8de8"
        MouseArea {
            anchors.fill:parent
            cursorShape:Qt.SizeHorCursor
            preventStealing:true
            property real startX:0
            property real startWidth:0
            onPressed: function(event) {editor.autoFit=false;startX=mapToItem(editor.parent,event.x,event.y).x; startWidth=editor.width}
            onPositionChanged: function(event) {
                if (pressed) {
                    const dx=mapToItem(editor.parent,event.x,event.y).x-startX
                    editor.documentRect=Qt.rect(editor.documentRect.x,editor.documentRect.y,Math.max(20,startWidth+dx)/editor.pageWidth,editor.documentRect.height)
                    preview.restart()
                }
            }
        }
    }
}
