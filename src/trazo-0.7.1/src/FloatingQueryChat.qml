pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: chat
    objectName: "floatingQueryChat"
    parent: Overlay.overlay
    popupType: Popup.Item
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape
    padding: 16

    width: parent ? Math.min(452, parent.width - 32) : 452
    height: parent ? Math.min(542, parent.height - 32) : 542
    x: parent ? parent.width - width - 16 : 0
    y: parent ? parent.height - height - 16 : 0

    property int contextPage: -1
    property string contextKind: ""
    property string contextText: ""
    property url contextImage: ""
    property var contextQuads: []

    readonly property var suggestedQuestions: [
        qsTr("Explain this step by step"),
        qsTr("Why is it important?"),
        qsTr("How does it relate to other concepts?"),
        qsTr("Give me an example")
    ]

    function openSelection(selection) {
        contextPage = selection.page
        contextKind = selection.kind
        contextText = selection.text || ""
        contextImage = selection.image || ""
        contextQuads = selection.quads || []
        conversation.clear()
        question.clear()
        const quoteViewport = quoteScroll.contentItem as Flickable
        quoteViewport.contentY = 0
        open()
        if (opened)
            question.forceActiveFocus()
    }

    function sendQuestion() {
        const message = question.text.trim()
        if (!message || contextPage < 0)
            return

        const turn = conversation.count / 2
        const response = turn > 0
            ? qsTr("Follow-up %1 uses the same selection from page %2. This simulation confirms that the context was kept.").arg(turn).arg(contextPage + 1)
            : contextKind === "text"
                ? qsTr("Text from page %1 is attached to this question. This simulation confirms that the quote was received.").arg(contextPage + 1)
                : qsTr("An image from page %1 is attached to this question. This simulation confirms that the crop was received.").arg(contextPage + 1)
        conversation.append({authorIsUser: true, body: message})
        conversation.append({authorIsUser: false, body: response})
        question.clear()
        question.forceActiveFocus()
        Qt.callLater(messages.positionViewAtEnd)
    }

    onOpened: question.forceActiveFocus()
    onClosed: {
        conversation.clear()
        question.clear()
        contextPage = -1
        contextKind = ""
        contextText = ""
        contextImage = ""
        contextQuads = []
    }

    background: Rectangle {
        color: "#20252c"
        border.color: "#414955"
        radius: 14
    }

    contentItem: ColumnLayout {
        spacing: 8

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Ask about this selection")
                font.pixelSize: 17
                font.weight: Font.DemiBold
            }

            ToolButton {
                objectName: "closeQueryChat"
                text: "×"
                font.pixelSize: 23
                Accessible.name: qsTr("Close")
                onClicked: chat.close()
            }
        }

        Label {
            text: qsTr("Local simulation · No content analysis")
            color: "#aeb9c8"
            font.pixelSize: 12
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: contextLayout.implicitHeight + 20
            color: "#181c22"
            border.color: "#414955"
            radius: 8

            ColumnLayout {
                id: contextLayout
                anchors.fill: parent
                anchors.margins: 10
                spacing: 6

                Label {
                    objectName: "queryContextPage"
                    text: chat.contextPage >= 0 ? qsTr("Page %1").arg(chat.contextPage + 1) : ""
                    color: "#aeb9c8"
                    font.pixelSize: 12
                }

                ScrollView {
                    id: quoteScroll
                    visible: chat.contextKind === "text"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(quote.implicitHeight, 88)
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                    TextArea {
                        id: quote
                        objectName: "queryContextText"
                        padding: 0
                        rightPadding: 10
                        readOnly: true
                        selectByMouse: true
                        text: chat.contextText
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        font.pixelSize: 14
                        background: null
                        Accessible.name: qsTr("Selected text")
                    }
                }

                Image {
                    objectName: "queryContextImage"
                    visible: chat.contextKind === "region"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 88
                    fillMode: Image.PreserveAspectFit
                    horizontalAlignment: Image.AlignLeft
                    source: chat.contextImage
                    cache: false
                    Accessible.role: Accessible.Graphic
                    Accessible.name: qsTr("Selected region")
                }
            }
        }

        ListModel {
            id: conversation
            objectName: "queryConversation"
        }

        ListView {
            id: messages
            objectName: "queryMessages"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 40
            clip: true
            spacing: 6
            model: conversation
            ScrollBar.vertical: ScrollBar {}

            delegate: Rectangle {
                id: bubble

                required property bool authorIsUser
                required property string body

                width: messages.width - 10
                height: turnContent.implicitHeight + 16
                radius: 8
                color: authorIsUser ? "#2e3846" : "#292f39"

                ColumnLayout {
                    id: turnContent
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 3

                    Label {
                        text: bubble.authorIsUser ? qsTr("You") : qsTr("Local simulation")
                        color: "#aeb9c8"
                        font.pixelSize: 11
                    }

                    Label {
                        Layout.fillWidth: true
                        text: bubble.body
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                    }
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            uniformCellWidths: true
            rowSpacing: 2
            columnSpacing: 6

            Repeater {
                model: chat.suggestedQuestions

                Button {
                    id: suggestion

                    required property int index
                    required property string modelData

                    objectName: "querySuggestion" + index
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: 42
                    flat: true
                    text: modelData
                    contentItem: Label {
                        text: suggestion.modelData
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.Wrap
                    }
                    onClicked: {
                        question.text = modelData
                        question.cursorPosition = question.length
                        question.forceActiveFocus()
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true

            TextField {
                id: question
                objectName: "queryQuestion"
                Layout.fillWidth: true
                selectByMouse: true
                placeholderText: qsTr("Write a question…")
                Accessible.name: qsTr("Question")
                onAccepted: chat.sendQuestion()
            }

            Button {
                objectName: "sendQueryQuestion"
                text: qsTr("Send")
                highlighted: true
                enabled: !!question.text.trim()
                onClicked: chat.sendQuestion()
            }
        }
    }
}
