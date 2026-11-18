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
    padding: 12

    required property var backend
    required property color accent
    required property color accentForeground
    signal requestArea()
    readonly property int margin: 16
    readonly property int minimumWidth: 396
    readonly property int minimumHeight: 450
    property real preferredWidth: 476
    property real preferredHeight: 558
    width: parent ? Math.min(preferredWidth, parent.width - 2 * margin) : preferredWidth
    height: parent ? Math.min(preferredHeight, parent.height - 2 * margin) : preferredHeight
    x: parent ? parent.width - width - margin : 0
    y: parent ? parent.height - height - margin : 0

    property string activeChatId: ""
    property var threads: []
    property var attachments: []
    property var lastAttachments: []
    property var profile: ({})
    property var profiles: []
    property bool loaded: false
    property string panel: ""

    readonly property color surface: "#20252c"
    readonly property color inset: "#181c22"
    readonly property color outline: "#414955"
    readonly property color muted: "#b5c0cf"
    readonly property var context: attachments.length ? attachments[attachments.length - 1]
                                                       : lastAttachments[lastAttachments.length - 1]
    readonly property int contextPage: context?.page ?? -1
    readonly property string contextKind: context?.kind ?? ""
    readonly property string contextText: context?.text ?? ""
    readonly property url contextImage: context?.image ?? ""
    readonly property var contextQuads: context?.quads ?? []
    readonly property var suggestedQuestions: [
        qsTr("Explícame esto paso a paso"),
        qsTr("¿Por qué es importante?"),
        qsTr("¿Con qué otros conceptos se relaciona?"),
        qsTr("Dame un ejemplo")
    ]

    function readHistory() {
        const history = backend.queryHistory()
        threads = history.chats ?? []
        activeChatId = history.activeId ?? ""
        const thread = threads.find(item => item.id === activeChatId)
        attachments = thread?.attachments ?? []
        lastAttachments = []
        conversation.entries = thread?.messages ?? []
        for (const message of conversation.entries) {
            if (message.attachments?.length)
                lastAttachments = message.attachments
        }
        question.text = thread?.prompt ?? ""
        Qt.callLater(messages.positionViewAtEnd)
    }

    function prepare() {
        if (loaded)
            return
        reloadProfiles()
        readHistory()
        loaded = true
    }

    function reloadProfiles() {
        profiles = backend.queryProfiles()
        profile = backend.queryProfile()
    }

    function selectProfile(provider, model) {
        if (backend.selectQueryProfile(provider, model))
            reloadProfiles()
    }

    function showProviderSetup() {
        providerName.clear()
        providerModel.clear()
        panel = "setup"
    }

    function ensureThread() {
        if (!activeChatId)
            activeChatId = backend.newQueryChat()
        return !!activeChatId
    }

    function storeDraft() {
        if (activeChatId)
            backend.saveQueryDraft(activeChatId, question.text, attachments)
    }

    function storePrompt() {
        if (ensureThread())
            backend.saveQueryPrompt(activeChatId, question.text)
    }

    function openSelection(selection) {
        prepare()
        if (ensureThread()) {
            attachments = attachments.concat([selection])
            storeDraft()
        }
        panel = ""
        open()
        if (opened)
            question.forceActiveFocus()
    }

    function removeAttachment(index) {
        attachments = attachments.filter((selection, position) => position !== index)
        storeDraft()
    }

    function newChat() {
        if (!backend.newQueryChat())
            return
        readHistory()
        panel = ""
        question.forceActiveFocus()
    }

    function activate(id) {
        if (!backend.activateQueryChat(id))
            return
        readHistory()
        panel = ""
        question.forceActiveFocus()
    }

    function sendQuestion() {
        const message = question.text.trim()
        if (!message || !ensureThread())
            return

        const response = attachments.length
            ? qsTr("PDF selections received by the local simulation: %1").arg(attachments.length)
            : lastAttachments.length
                ? qsTr("Local simulation kept the previous PDF selections for this follow-up.")
                : qsTr("Local simulation received your question.")
        if (!backend.appendQueryTurn(activeChatId, message, response, attachments))
            return
        conversation.entries = conversation.entries.concat([
            {authorIsUser: true, body: message, attachments: attachments},
            {authorIsUser: false, body: response, attachments: []}
        ])
        if (attachments.length)
            lastAttachments = attachments
        attachments = []
        question.clear()
        question.forceActiveFocus()
        Qt.callLater(messages.positionViewAtEnd)
    }

    function addArea() {
        close()
        requestArea()
    }

    onAboutToShow: prepare()
    onOpened: question.forceActiveFocus()
    onClosed: panel = ""

    component ChatButton: Button {
        id: control
        font.pixelSize: 13
        font.weight: Font.Medium
        horizontalPadding: 10
        verticalPadding: 6
        implicitHeight: 34
        background: Rectangle {
            radius: 6
            color: control.highlighted ? chat.accent
                  : control.down || control.hovered ? "#323b47" : chat.inset
            border.color: control.activeFocus ? chat.accent : chat.outline
            border.width: control.highlighted ? 0 : 1
            opacity: control.enabled ? 1 : .55
        }
        contentItem: Label {
            text: control.text
            color: control.highlighted ? chat.accentForeground : "#e8edf5"
            elide: Text.ElideRight
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font: control.font
            opacity: control.enabled ? 1 : .65
        }
    }

    component SelectionCard: Rectangle {
        id: card
        required property var selection
        property int attachmentIndex: -1
        readonly property bool pending: attachmentIndex >= 0
        implicitWidth: pending ? 156 : 128
        implicitHeight: 89
        radius: 7
        color: chat.inset
        border.color: chat.outline
        clip: true
        Accessible.name: pageLabel.text + " · " + documentLabel.text

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 7
            spacing: 3

            RowLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    id: pageLabel
                    Layout.fillWidth: true
                    text: qsTr("Page %1").arg(card.selection.page + 1)
                    color: chat.muted
                    font.pixelSize: 11
                }
                ToolButton {
                    visible: card.pending
                    objectName: "removeQueryAttachment" + card.attachmentIndex
                    Layout.preferredWidth: 24
                    Layout.preferredHeight: 20
                    text: "×"
                    Accessible.name: qsTr("Remove selection")
                    onClicked: chat.removeAttachment(card.attachmentIndex)
                }
            }
            Image {
                objectName: card.pending ? "queryContextImage" : "sentQueryContextImage"
                visible: card.selection.kind === "region" || card.selection.kind === "page"
                Layout.fillWidth: true
                Layout.fillHeight: true
                fillMode: Image.PreserveAspectFit
                horizontalAlignment: Image.AlignLeft
                source: visible ? card.selection.image : ""
                cache: false
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("Selected region")
            }
            Label {
                objectName: card.pending ? "queryContextText" : "sentQueryContextText"
                visible: card.selection.kind === "text"
                Layout.fillWidth: true
                Layout.fillHeight: true
                textFormat: Text.PlainText
                text: card.selection.text || ""
                wrapMode: Text.Wrap
                elide: Text.ElideRight
                maximumLineCount: 2
                font.pixelSize: 12
            }
            Label {
                id: documentLabel
                Layout.fillWidth: true
                visible: !!text
                text: card.selection.documentName || ""
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: chat.muted
                font.pixelSize: 10
                HoverHandler { id: sourceHover }
                ToolTip.visible: sourceHover.hovered
                ToolTip.delay: 400
                ToolTip.text: card.selection.documentPath || text
            }
        }
    }

    background: Rectangle {
        color: chat.surface
        border.color: chat.outline
        radius: 12
    }

    contentItem: Item {
        WheelHandler {
            // Keep wheel events inside the popup even when there is nothing to scroll.
            enabled: chat.visible
            onWheel: event => { event.accepted = true }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    text: qsTr("PDF Chat")
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }
                ChatButton {
                    objectName: "openQueryHistory"
                    text: qsTr("History")
                    onClicked: {
                        if (chat.panel === "history") {
                            chat.panel = ""
                            question.forceActiveFocus()
                        } else {
                            chat.threads = chat.backend.queryHistory().chats ?? []
                            chat.panel = "history"
                        }
                    }
                }
                ChatButton {
                    objectName: "newQueryChat"
                    text: qsTr("New chat")
                    onClicked: chat.newChat()
                }
                ChatButton {
                    objectName: "closeQueryChat"
                    text: "×"
                    font.pixelSize: 19
                    Accessible.name: qsTr("Close")
                    onClicked: chat.close()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ChatButton {
                    id: modelSelector
                    objectName: "queryModelSelector"
                    Layout.maximumWidth: 216
                    text: (chat.profile.model || (chat.profiles.length
                           ? qsTr("Local simulation") : qsTr("Choose model"))) + "  ▾"
                    Accessible.name: qsTr("Choose model")
                    onClicked: {
                        if (chat.profiles.length)
                            modelMenu.open()
                        else
                            chat.showProviderSetup()
                    }
                    Menu {
                        id: modelMenu
                        objectName: "queryModelMenu"
                        popupType: Popup.Item
                        exit: Transition {}
                        y: modelSelector.height
                        width: Math.max(modelSelector.width, 214)
                        MenuItem {
                            objectName: "queryLocalModel"
                            text: qsTr("Local simulation")
                            checkable: true
                            checked: !chat.profile.model
                            onTriggered: chat.selectProfile("", "")
                        }
                        Instantiator {
                            model: chat.profiles
                            onObjectAdded: (index, item) => modelMenu.insertItem(index + 1, item)
                            onObjectRemoved: (index, item) => modelMenu.removeItem(item)
                            delegate: MenuItem {
                                required property int index
                                required property var modelData
                                objectName: "queryModelOption" + index
                                text: modelData.provider + " · " + modelData.model
                                checkable: true
                                checked: modelData.provider === chat.profile.provider &&
                                         modelData.model === chat.profile.model
                                onTriggered: chat.selectProfile(modelData.provider, modelData.model)
                            }
                        }
                        MenuItem {
                            objectName: "queryProviderSetup"
                            text: qsTr("Add provider…")
                            onTriggered: chat.showProviderSetup()
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Local simulation")
                    color: chat.muted
                    font.pixelSize: 12
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: chat.outline
            }

            QtObject {
                id: conversation
                objectName: "queryConversation"
                property var entries: []
                readonly property int count: entries.length
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 48

                Label {
                    anchors.centerIn: parent
                    width: parent.width - 32
                    visible: chat.panel === "" && conversation.count === 0
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("Ask a question about your PDF.")
                    color: chat.muted
                    font.pixelSize: 15
                }

                ListView {
                    id: messages
                    objectName: "queryMessages"
                    anchors.fill: parent
                    visible: chat.panel === ""
                    clip: true
                    spacing: 10
                    model: conversation.entries
                    ScrollBar.vertical: ScrollBar {}

                    delegate: Item {
                        id: turn
                        required property var modelData
                        readonly property bool authorIsUser: modelData.authorIsUser
                        width: messages.width
                        height: bubble.height

                        Rectangle {
                            id: bubble
                            width: Math.min(turn.width - 13, Math.max(turn.width * .76, 200))
                            anchors.right: turn.authorIsUser ? parent.right : undefined
                            anchors.rightMargin: turn.authorIsUser ? 9 : 0
                            height: bubbleContent.implicitHeight + 18
                            radius: 8
                            color: turn.authorIsUser ? "#344052" : "#292f39"

                            ColumnLayout {
                                id: bubbleContent
                                anchors.fill: parent
                                anchors.margins: 9
                                spacing: 5

                                Label {
                                    text: turn.authorIsUser ? qsTr("You") : qsTr("Local simulation")
                                    color: chat.muted
                                    font.pixelSize: 11
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: turn.modelData.body
                                    textFormat: Text.PlainText
                                    wrapMode: Text.Wrap
                                    font.pixelSize: 14
                                }

                                ListView {
                                    visible: count > 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 94
                                    orientation: ListView.Horizontal
                                    spacing: 6
                                    clip: true
                                    model: turn.modelData.attachments
                                    ScrollBar.horizontal: ScrollBar {}
                                    delegate: SelectionCard {
                                        required property var modelData
                                        selection: modelData
                                    }
                                }
                            }
                        }
                    }
                }

                ListView {
                    id: historyList
                    objectName: "queryHistoryList"
                    anchors.fill: parent
                    visible: chat.panel === "history"
                    clip: true
                    spacing: 5
                    model: chat.threads
                    ScrollBar.vertical: ScrollBar {}

                    delegate: ChatButton {
                        required property int index
                        required property var modelData
                        objectName: "queryHistoryEntry" + index
                        width: historyList.width - 9
                        highlighted: modelData.id === chat.activeChatId
                        text: modelData.title || qsTr("New chat")
                        onClicked: chat.activate(modelData.id)
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: historyList.count === 0
                        text: qsTr("No saved chats yet.")
                        color: chat.muted
                    }
                }

                ColumnLayout {
                    id: setup
                    anchors.fill: parent
                    visible: chat.panel === "setup" || chat.panel === "profile"
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Provider settings")
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Add a provider name and model identifier to make the model available in this menu. Trazo runs every reply as a local simulation.")
                        wrapMode: Text.WordWrap
                        color: chat.muted
                    }

                    RowLayout {
                        visible: chat.panel === "setup"
                        ChatButton {
                            objectName: "addQueryProvider"
                            text: qsTr("Add provider")
                            onClicked: {
                                chat.panel = "profile"
                                providerName.forceActiveFocus()
                            }
                        }
                        ChatButton {
                            text: qsTr("Cancel")
                            onClicked: {
                                chat.panel = ""
                                question.forceActiveFocus()
                            }
                        }
                    }
                    TextField {
                        id: providerName
                        objectName: "queryProviderName"
                        visible: chat.panel === "profile"
                        Layout.fillWidth: true
                        placeholderText: qsTr("Provider name")
                        Accessible.name: placeholderText
                        maximumLength: 100
                    }
                    TextField {
                        id: providerModel
                        objectName: "queryProviderModel"
                        visible: chat.panel === "profile"
                        Layout.fillWidth: true
                        placeholderText: qsTr("Model identifier")
                        Accessible.name: placeholderText
                        maximumLength: 160
                    }
                    RowLayout {
                        visible: chat.panel === "profile"
                        ChatButton {
                            objectName: "saveQueryProvider"
                            text: qsTr("Save model")
                            highlighted: true
                            enabled: !!providerName.text.trim() && !!providerModel.text.trim()
                            onClicked: {
                                if (chat.backend.saveQueryProfile(providerName.text, providerModel.text)) {
                                    chat.reloadProfiles()
                                    chat.panel = ""
                                    question.forceActiveFocus()
                                }
                            }
                        }
                        ChatButton {
                            text: qsTr("Cancel")
                            onClicked: {
                                chat.panel = ""
                                question.forceActiveFocus()
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }

            GridLayout {
                visible: chat.panel === ""
                Layout.fillWidth: true
                columns: 2
                uniformCellWidths: true
                rowSpacing: 5
                columnSpacing: 5

                Repeater {
                    model: chat.suggestedQuestions

                    ChatButton {
                        id: suggestion
                        required property int index
                        required property string modelData

                        objectName: "querySuggestion" + index
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: modelData
                        contentItem: Label {
                            text: suggestion.text
                            color: "#e8edf5"
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.WordWrap
                        }
                        onClicked: {
                            question.text = modelData
                            question.cursorPosition = question.length
                            chat.storePrompt()
                            question.forceActiveFocus()
                        }
                    }
                }
            }

            Rectangle {
                id: composer
                visible: chat.panel === ""
                Layout.fillWidth: true
                Layout.preferredHeight: composerContent.implicitHeight + 14
                radius: 9
                color: chat.inset
                border.color: chat.outline

                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: areaMenu.popup()
                }

                ColumnLayout {
                    id: composerContent
                    anchors.fill: parent
                    anchors.margins: 7
                    spacing: 4

                    ListView {
                        id: pendingSelections
                        objectName: "queryAttachments"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 95
                        visible: count > 0
                        clip: true
                        orientation: ListView.Horizontal
                        spacing: 6
                        model: chat.attachments
                        ScrollBar.horizontal: ScrollBar {}
                        onCountChanged: if (count) Qt.callLater(positionViewAtEnd)

                        delegate: SelectionCard {
                            required property int index
                            required property var modelData
                            objectName: "queryAttachment" + index
                            selection: modelData
                            attachmentIndex: index
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 5

                        ChatButton {
                            id: addButton
                            objectName: "queryAddArea"
                            text: "+"
                            font.pixelSize: 19
                            Accessible.name: qsTr("Add another area")
                            ToolTip.text: Accessible.name
                            ToolTip.visible: hovered
                            ToolTip.delay: 400
                            enabled: chat.backend?.loaded ?? false
                            onClicked: areaMenu.open()

                            Menu {
                                id: areaMenu
                                objectName: "queryAreaMenu"
                                popupType: Popup.Item
                                exit: Transition {}
                                y: -height
                                MenuItem {
                                    objectName: "queryAddAreaAction"
                                    text: qsTr("Add another area")
                                    enabled: addButton.enabled
                                    onTriggered: chat.addArea()
                                }
                            }
                        }
                        TextField {
                            id: question
                            objectName: "queryQuestion"
                            Layout.fillWidth: true
                            selectByMouse: true
                            placeholderText: qsTr("Write a question…")
                            Accessible.name: qsTr("Question")
                            onTextEdited: chat.storePrompt()
                            onAccepted: chat.sendQuestion()
                        }
                        ChatButton {
                            objectName: "sendQueryQuestion"
                            text: qsTr("Send")
                            highlighted: true
                            enabled: !!question.text.trim()
                            onClicked: chat.sendQuestion()
                        }
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: chat.backend?.queryHistoryError ?? ""
                visible: !!text
                color: "#ffb7ae"
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: 12
            }
        }

        Item {
            objectName: "queryResizeHandle"
            x: -chat.padding
            y: -chat.padding
            width: 18
            height: 18
            z: 1
            Accessible.name: qsTr("Resize chat")
            DragHandler {
                id: resize
                target: null
                cursorShape: Qt.SizeFDiagCursor
                property real startWidth
                property real startHeight
                onActiveChanged: if (active) {
                    startWidth = chat.width
                    startHeight = chat.height
                }
                onActiveTranslationChanged: if (active && chat.parent) {
                    const maxWidth = chat.parent.width - 2 * chat.margin
                    const maxHeight = chat.parent.height - 2 * chat.margin
                    chat.preferredWidth = Math.min(maxWidth, Math.max(chat.minimumWidth, startWidth - activeTranslation.x))
                    chat.preferredHeight = Math.min(maxHeight, Math.max(chat.minimumHeight, startHeight - activeTranslation.y))
                }
            }
            Repeater {
                model: 3
                Rectangle {
                    required property int index
                    x: 3 + 4 * index
                    y: 11 - 4 * index
                    width: 2
                    height: 2
                    radius: 1
                    color: chat.muted
                }
            }
        }
    }
}
