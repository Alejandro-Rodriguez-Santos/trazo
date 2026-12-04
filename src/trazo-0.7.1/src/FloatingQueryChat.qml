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
    readonly property int minimumWidth: 320
    readonly property int minimumHeight: 360
    property real preferredWidth: 476
    property real preferredHeight: 558
    width: parent ? Math.min(preferredWidth, parent.width - 2 * margin) : preferredWidth
    height: parent ? Math.min(preferredHeight, parent.height - 2 * margin) : preferredHeight
    property real preferredX: -1
    property real preferredY: -1
    readonly property bool narrow: availableWidth < 360
    x: parent ? Math.max(margin, Math.min(preferredX < 0 ? parent.width - width - margin : preferredX,
                                         parent.width - width - margin)) : 0
    y: parent ? Math.max(margin, Math.min(preferredY < 0 ? parent.height - height - margin : preferredY,
                                         parent.height - height - margin)) : 0

    property string activeChatId: ""
    property var threads: []
    property var attachments: []
    property var lastAttachments: []
    property var profile: ({})
    property var profiles: []
    property var ai: typeof queryAi !== "undefined" ? queryAi : null
    property bool aiSending: false
    property var pendingTurn: ({})
    property string streamingBody: ""
    property string pendingDelta: ""
    property int streamingIndex: -1

    Timer {
        id: streamFlush
        interval: 50
        onTriggered: chat.flushStream()
    }
    function flushStream() {
        if (!pendingDelta || resize.active) return
        streamingBody += pendingDelta
        pendingDelta = ""
        messages.requestFollowTail()
    }
    function resetStream() {
        streamFlush.stop()
        pendingDelta = ""
        streamingIndex = -1
        streamingBody = ""
    }
    function replaceVisibleResponse(index, body) {
        const entries = conversation.entries.slice()
        entries[index] = {authorIsUser: false, body: body, attachments: []}
        conversation.entries = entries
    }
    function regenerateResponse(index) {
        const entries = conversation.entries
        if (aiSending || ai?.busy || index !== entries.length - 1 || index < 1
                || entries[index].authorIsUser || !entries[index - 1].authorIsUser)
            return
        if (!realProvider) {
            const body = entries[index].body
            if (backend.replaceQueryResponse(activeChatId, index, body))
                replaceVisibleResponse(index, body)
            return
        }
        const confirmed = profile.provider === "OpenAI" ? noCreditsConfirmed : freeGeminiConfirmed
        if (!ai || !confirmed) {
            panel = "connections"
            aiNotice = "Revisa y confirma los ajustes sin gasto adicional antes de enviar."
            return
        }
        pendingTurn = {id: activeChatId, entries: entries, regenerateIndex: index}
        if (!ai.command({action: "send", provider: profile.provider, model: profile.model,
                         noExtraCostConfirmed: confirmed, messages: entries.slice(0, index)})) {
            pendingTurn = ({})
            return
        }
        resetStream()
        streamingIndex = index
        aiSending = true
        messages.requestFollowTail()
    }
    property bool noCreditsConfirmed: false
    property bool freeGeminiConfirmed: false
    property string aiNotice: ""
    property string verifiedAccount: ""
    readonly property bool realProvider: profile.provider === "OpenAI" || profile.provider === "Gemini"
    property bool loaded: false
    property string panel: ""
    property string renameChatId: ""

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
        messages.resumeFollowing()
    }

    function prepare() {
        if (loaded)
            return
        reloadProfiles()
        if (ai)
            ai.command({action: "status"})
        readHistory()
        loaded = true
    }

    function reloadProfiles() {
        profiles = backend.queryProfiles().filter(item => item.provider !== "OpenAI" && item.provider !== "Gemini")
        if (ai?.status.models)
            profiles = profiles.concat(ai.status.models)
        profile = backend.queryProfile()
    }

    function selectProfile(provider, model) {
        if (ai?.busy)
            return
        if ((provider === "OpenAI" || provider === "Gemini")
                ? backend.saveQueryProfile(provider, model)
                : backend.selectQueryProfile(provider, model))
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
        if (aiSending) return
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
        if (aiSending) return
        if (!backend.newQueryChat())
            return
        readHistory()
        panel = ""
        question.forceActiveFocus()
    }

    function activate(id) {
        if (aiSending) return
        if (!backend.activateQueryChat(id))
            return
        readHistory()
        panel = ""
        question.forceActiveFocus()
    }

    function renameThread(id, title) {
        renameChatId = id
        renameTitle.text = title
        renameDialog.open()
    }

    Dialog {
        id: renameDialog
        objectName: "queryRenameDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(360, parent ? parent.width - 32 : 360)
        title: qsTr("Rename chat")
        modal: true
        standardButtons: Dialog.Save | Dialog.Cancel
        onOpened: {
            standardButton(Dialog.Save).enabled = !!renameTitle.text.trim()
            renameTitle.forceActiveFocus()
            renameTitle.selectAll()
        }
        onAccepted: {
            if (chat.backend.renameQueryChat(chat.renameChatId, renameTitle.text))
                chat.readHistory()
        }
        TextField {
            id: renameTitle
            objectName: "queryRenameTitle"
            width: parent.width
            maximumLength: 160
            selectByMouse: true
            placeholderText: qsTr("Chat name")
            Accessible.name: placeholderText
            onTextChanged: if (renameDialog.standardButton(Dialog.Save))
                               renameDialog.standardButton(Dialog.Save).enabled = !!text.trim()
            onAccepted: if (text.trim()) renameDialog.accept()
        }
    }

    function sendQuestion() {
        const message = question.text.trim()
        if (!message || ai?.busy || !ensureThread())
            return

        if (realProvider) {
            if (!ai) {
                aiNotice = "La conexión IA no está disponible en esta sesión."
                return
            }
            const confirmed = profile.provider === "OpenAI" ? noCreditsConfirmed : freeGeminiConfirmed
            if (!confirmed) {
                panel = "connections"
                aiNotice = "Revisa y confirma los ajustes sin gasto adicional antes de enviar."
                return
            }
            const userTurn = {authorIsUser: true, body: message, attachments: attachments}
            pendingTurn = {id: activeChatId, question: message, attachments: attachments,
                           entries: conversation.entries}
            if (!ai.command({action: "send", provider: profile.provider, model: profile.model,
                             noExtraCostConfirmed: confirmed,
                             messages: conversation.entries.concat([userTurn])}))
                return
            resetStream()
            aiSending = true
            streamingIndex = conversation.entries.length + 1
            conversation.entries = conversation.entries.concat([userTurn,
                                      {authorIsUser: false, body: "", attachments: []}])
            messages.requestFollowTail()
            return
        }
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
        messages.requestFollowTail()
    }

    Connections {
        target: chat.ai
        enabled: !!chat.ai
        function onChanged() {
            if (chat.verifiedAccount !== (chat.ai.status.active ?? "")) {
                chat.noCreditsConfirmed = false
                chat.verifiedAccount = chat.ai.status.active ?? ""
            }
            if (!chat.ai.status.openai) chat.noCreditsConfirmed = false
            chat.reloadProfiles()
        }
        function onNotice(message) { chat.aiNotice = message }
        function onDelta(text) {
            if (!chat.aiSending) return
            chat.pendingDelta += text
            if (!streamFlush.running) streamFlush.start()
        }
        function onCompleted(text) {
            if (!chat.aiSending) return
            const turn = chat.pendingTurn
            const regenerating = turn.regenerateIndex !== undefined
            const saved = regenerating
                ? chat.backend.replaceQueryResponse(turn.id, turn.regenerateIndex, text)
                : chat.backend.appendQueryTurn(turn.id, turn.question, text, turn.attachments)
            if (!saved) {
                conversation.entries = turn.entries
            } else {
                chat.replaceVisibleResponse(regenerating ? turn.regenerateIndex : conversation.count - 1, text)
                if (!regenerating) {
                    if (turn.attachments.length) chat.lastAttachments = turn.attachments
                    chat.attachments = []
                    question.clear()
                }
            }
            chat.resetStream()
            chat.aiSending = false
            chat.pendingTurn = ({})
            messages.requestFollowTail()
        }
        function onFailed(message) {
            chat.aiNotice = message
            if (!chat.aiSending) return
            conversation.entries = chat.pendingTurn.entries
            chat.resetStream()
            chat.aiSending = false
            chat.pendingTurn = ({})
        }
    }

    function addArea() {
        if (aiSending) return
        close()
        requestArea()
    }

    onAboutToShow: prepare()
    onOpened: question.forceActiveFocus()
    onClosed: { panel = ""; geminiKey.clear() }

    function quoteSelection(text) {
        if (!text || aiSending) return
        question.text = "> " + text.trim().replace(/\n/g, "\n> ") + "\n\n" + question.text
        storePrompt()
        question.forceActiveFocus()
        question.cursorPosition = question.length
    }

    TextEdit {
        id: clipboardText
        visible: false
        function copyMessage(body) {
            text = body
            selectAll()
            copy()
            deselect()
        }
    }

    Popup {
        id: imagePreview
        objectName: "queryImagePreview"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: parent ? parent.width - 48 : 800
        height: parent ? parent.height - 48 : 600
        modal: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        padding: 12
        background: Rectangle { color: chat.inset; radius: 10; border.color: chat.outline }
        Image {
            id: previewImage
            anchors.fill: parent
            anchors.topMargin: 36
            fillMode: Image.PreserveAspectFit
        }
        ChatButton {
            anchors.right: parent.right
            text: "×"
            Accessible.name: qsTr("Close preview")
            onClicked: imagePreview.close()
        }
    }

    component ChatButton: Button {
        id: control
        font.pixelSize: 13
        font.weight: Font.Medium
        horizontalPadding: 14
        verticalPadding: 9
        implicitHeight: Math.max(40, contentItem.implicitHeight + topPadding + bottomPadding)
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
        implicitWidth: ListView.view ? ListView.view.width : chat.availableWidth - 48
        implicitHeight: selection.kind === "text" ? 125 : cardColumn.implicitHeight + 14
        radius: 7
        color: chat.inset
        border.color: chat.outline
        clip: true
        Accessible.name: pageLabel.text + " · " + documentLabel.text

        ColumnLayout {
            id: cardColumn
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
                id: captureImage
                objectName: card.pending ? "queryContextImage" : "sentQueryContextImage"
                visible: card.selection.kind === "region" || card.selection.kind === "page"
                Layout.fillWidth: true
                Layout.preferredHeight: sourceSize.width > 0 ? Math.min(240, width * sourceSize.height / sourceSize.width) : 0
                fillMode: Image.PreserveAspectFit
                horizontalAlignment: Image.AlignLeft
                source: visible ? card.selection.image : ""
                cache: false
                TapHandler {
                    onTapped: {
                        previewImage.source = card.selection.image
                        imagePreview.open()
                    }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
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
                maximumLineCount: 4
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
        Flickable {
            id: panelScroll
            objectName: "queryPanelScroll"
            anchors.fill: parent
            clip: true
            contentWidth: width
            contentHeight: Math.max(height, mainLayout.implicitHeight)
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            ScrollBar.vertical: ScrollBar {}
            WheelHandler {
                enabled: panelScroll.contentHeight > panelScroll.height
                target: null
                onWheel: event => {
                    const delta = event.pixelDelta.y || event.angleDelta.y / 120 * 48
                    panelScroll.contentY = Math.max(0, Math.min(panelScroll.contentHeight - panelScroll.height,
                                                               panelScroll.contentY - delta))
                    event.accepted = true
                }
            }

            Item {
                width: panelScroll.width
                height: panelScroll.contentHeight

                ColumnLayout {
                    id: mainLayout
                    anchors.fill: parent
                    spacing: 8

                    GridLayout {
                        Layout.fillWidth: true
                        columns: chat.narrow ? 3 : 4
                        columnSpacing: 6
                        rowSpacing: 6

                        Item {
                            objectName: "queryDragHeader"
                            Layout.fillWidth: true
                            Layout.columnSpan: chat.narrow ? 3 : 1
                            Layout.minimumWidth: 60
                            implicitHeight: 40
                            Label {
                                anchors.fill: parent
                                text: qsTr("PDF Chat")
                                font.pixelSize: 17
                                font.weight: Font.DemiBold
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                            }
                            DragHandler {
                                target: null
                                cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                property real startX
                                property real startY
                                onActiveChanged: if (active) {
                                    startX = chat.x
                                    startY = chat.y
                                }
                                onActiveTranslationChanged: if (active && chat.parent) {
                                    chat.preferredX = Math.max(chat.margin, Math.min(startX + activeTranslation.x,
                                                                chat.parent.width - chat.width - chat.margin))
                                    chat.preferredY = Math.max(chat.margin, Math.min(startY + activeTranslation.y,
                                                                chat.parent.height - chat.height - chat.margin))
                                }
                            }
                        }
                        ChatButton {
                            objectName: "openQueryHistory"
                            Layout.fillWidth: chat.narrow
                            Layout.minimumWidth: 0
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
                            Layout.fillWidth: chat.narrow
                            Layout.minimumWidth: 0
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
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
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
                                        text: modelData.provider + " · " + (modelData.label || modelData.model)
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
                            text: chat.realProvider ? (chat.profile.provider === "OpenAI" ? "Usando tu plan ChatGPT" : "Gemini · clave propia") : qsTr("Local simulation")
                            color: chat.muted
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                            Layout.minimumWidth: 0
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        ChatButton {
                            text: "Conexiones IA"
                            objectName: "queryAiConnections"
                            onClicked: chat.panel = chat.panel === "connections" ? "" : "connections"
                        }
                        ChatButton {
                            visible: !!chat.ai?.busy
                            text: "Cancelar"
                            onClicked: chat.ai.cancel()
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
                        Layout.minimumHeight: chat.panel === "setup" || chat.panel === "profile"
                                              ? setup.implicitHeight : 100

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
                            // Keep the reading position independent of changes to the model or
                            // the measured height of a partially generated answer.
                            property bool followTail: true
                            readonly property bool nearTail: contentY + height >= originY + contentHeight - 3
                            function requestFollowTail() {
                                if (followTail)
                                    tailFollow.restart()
                            }
                            function followAfterLayout() {
                                if (!followTail)
                                    return
                                contentY = originY + Math.max(0, contentHeight - height)
                            }
                            function resumeFollowing() {
                                followTail = true
                                requestFollowTail()
                            }
                            Timer {
                                id: tailFollow
                                interval: 16
                                onTriggered: messages.followAfterLayout()
                            }
                            onCountChanged: requestFollowTail()
                            onContentHeightChanged: requestFollowTail()
                            onHeightChanged: requestFollowTail()
                            onContentYChanged: {
                                if (moving || messageScrollBar.pressed)
                                    followTail = nearTail
                            }
                            onMovementEnded: followTail = nearTail
                            ScrollBar.vertical: ScrollBar {
                                id: messageScrollBar
                                onPressedChanged: {
                                    if (pressed)
                                        messages.followTail = false
                                    else
                                        messages.followTail = messages.nearTail
                                }
                            }
                            WheelHandler {
                                target: null
                                onWheel: event => {
                                    const delta = event.pixelDelta.y || event.angleDelta.y / 120 * 48
                                    if (!delta) {
                                        event.accepted = false
                                        return
                                    }
                                    messages.cancelFlick()
                                    messages.followTail = false
                                    messages.contentY = Math.max(messages.originY,
                                        Math.min(messages.originY + Math.max(0, messages.contentHeight - messages.height),
                                                 messages.contentY - delta))
                                    messages.followTail = messages.nearTail
                                    event.accepted = true
                                }
                            }

                            delegate: Item {
                                id: turn
                                required property var modelData
                                required property int index
                                readonly property bool authorIsUser: modelData.authorIsUser
                                readonly property string displayBody: index === chat.streamingIndex ? chat.streamingBody : modelData.body
                                width: messages.width
                                height: bubble.height
                                onHeightChanged: messages.requestFollowTail()

                                Rectangle {
                                    id: bubble
                                    width: turn.width - 13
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
                                            text: turn.authorIsUser ? qsTr("You") : "Asistente"
                                            color: chat.muted
                                            font.pixelSize: 11
                                        }
                                        TextArea {
                                            id: messageBody
                                            Layout.fillWidth: true
                                            objectName: "queryMessageBody"
                                            property real renderWidth: 80
                                            Binding {
                                                target: messageBody
                                                property: "renderWidth"
                                                value: Math.max(80, Math.floor(messageBody.width))
                                                when: !resize.active
                                                restoreMode: Binding.RestoreNone
                                            }
                                            text: turn.authorIsUser ? turn.displayBody
                                                  : chat.backend.renderQueryResponse(turn.displayBody, renderWidth)
                                            textFormat: turn.authorIsUser ? TextEdit.PlainText : TextEdit.RichText
                                            readOnly: true
                                            selectByMouse: true
                                            persistentSelection: true
                                            wrapMode: TextEdit.Wrap
                                            font.pixelSize: 14
                                            color: "#e8edf5"
                                            selectionColor: chat.accent
                                            selectedTextColor: chat.accentForeground
                                            padding: 0
                                            background: null
                                            TapHandler {
                                                acceptedButtons: Qt.RightButton
                                                onTapped: messageMenu.popup()
                                            }
                                            Menu {
                                                id: messageMenu
                                                MenuItem {
                                                    text: qsTr("Copy selection")
                                                    enabled: !!messageBody.selectedText
                                                    onTriggered: messageBody.copy()
                                                }
                                                MenuItem {
                                                    text: qsTr("Quote selection")
                                                    enabled: !!messageBody.selectedText && !chat.aiSending
                                                    onTriggered: chat.quoteSelection(messageBody.selectedText)
                                                }
                                                MenuItem {
                                                    text: qsTr("Copy message")
                                                    onTriggered: clipboardText.copyMessage(turn.displayBody)
                                                }
                                            }
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            ToolButton {
                                                objectName: "queryCopyMessage" + turn.index
                                                text: "⧉"
                                                Accessible.name: qsTr("Copy message")
                                                ToolTip.text: Accessible.name
                                                ToolTip.visible: hovered
                                                onClicked: clipboardText.copyMessage(turn.displayBody)
                                            }
                                            ToolButton {
                                                objectName: "queryQuoteSelection" + turn.index
                                                text: "❞"
                                                visible: !!messageBody.selectedText
                                                enabled: !chat.aiSending
                                                Accessible.name: qsTr("Quote selection")
                                                ToolTip.text: Accessible.name
                                                ToolTip.visible: hovered
                                                onClicked: chat.quoteSelection(messageBody.selectedText)
                                            }
                                            ToolButton {
                                                objectName: "queryRegenerateResponse" + turn.index
                                                text: "↻"
                                                visible: !turn.authorIsUser && turn.index === conversation.count - 1
                                                enabled: !chat.aiSending && !chat.ai?.busy
                                                Accessible.name: qsTr("Regenerate response")
                                                ToolTip.text: Accessible.name
                                                ToolTip.visible: hovered
                                                onClicked: chat.regenerateResponse(turn.index)
                                            }
                                            Item { Layout.fillWidth: true }
                                        }

                                        ListView {
                                            visible: count > 0
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: contentItem.childrenRect.height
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

                            delegate: RowLayout {
                                id: historyEntry
                                required property int index
                                required property var modelData
                                width: historyList.width - 9
                                spacing: 5
                                ChatButton {
                                    objectName: "queryHistoryEntry" + historyEntry.index
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    highlighted: historyEntry.modelData.id === chat.activeChatId
                                    text: historyEntry.modelData.title || qsTr("New chat")
                                    onClicked: chat.activate(historyEntry.modelData.id)
                                }
                                ChatButton {
                                    objectName: "queryRenameChat" + historyEntry.index
                                    text: qsTr("Rename")
                                    onClicked: chat.renameThread(historyEntry.modelData.id, historyEntry.modelData.title || "")
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                visible: historyList.count === 0
                                text: qsTr("No saved chats yet.")
                                color: chat.muted
                            }
                        }

                        ScrollView {
                            anchors.fill: parent
                            visible: chat.panel === "connections"
                            clip: true
                            contentWidth: availableWidth
                            ColumnLayout {
                                width: parent.width
                                spacing: 8
                                Label { text: "Conexiones IA"; font.bold: true; color: "white" }
                                Label {
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    color: chat.muted
                                    text: "Solo se envían al proveedor elegido la conversación y sus selecciones al pulsar Enviar. No hay cambio automático a pago ni compra de créditos."
                                }
                                Label { text: "ChatGPT Plus / Pro elegible"; color: "white" }
                                ComboBox {
                                    Layout.fillWidth: true
                                    model: chat.ai?.status.accounts ?? []
                                    textRole: "label"
                                    valueRole: "id"
                                    currentIndex: model.findIndex(item => item.id === chat.ai?.status.active)
                                    enabled: !chat.ai?.busy
                                    onActivated: chat.ai.command({action: "select", id: currentValue})
                                }
                                RowLayout {
                                    ChatButton {
                                        text: "Continuar con ChatGPT"
                                        enabled: !!chat.ai && !chat.ai.busy
                                        onClicked: chat.ai.command({action: "signin", provider: "OpenAI"})
                                    }
                                    ChatButton {
                                        text: "Otra cuenta"
                                        enabled: !!chat.ai && !chat.ai.busy
                                        onClicked: chat.ai.command({action: "signin", provider: "OpenAI", new: true})
                                    }
                                }
                                CheckBox {
                                    Layout.fillWidth: true
                                    checked: chat.noCreditsConfirmed
                                    onToggled: chat.noCreditsConfirmed = checked
                                    contentItem: Label {
                                        text: "He desactivado el uso de créditos para Trazo en ChatGPT."
                                        wrapMode: Text.Wrap; color: chat.muted
                                        leftPadding: 32
                                    }
                                }
                                Label {
                                    Layout.fillWidth: true; wrapMode: Text.Wrap; color: chat.muted
                                    text: "El proveedor puede usar créditos si están permitidos. Trazo no puede verificar ese ajuste ni garantizar su estado. Confírmalo en cada sesión. El acceso OAuth depende de la elegibilidad de tu cuenta."
                                }
                                RowLayout {
                                    ChatButton { text: "Gestionar uso"; onClicked: Qt.openUrlExternally("https://chatgpt.com/settings/usage") }
                                    ChatButton { text: "Desconectar"; enabled: !!chat.ai?.status.openai && !chat.ai?.busy; onClicked: chat.ai.command({action: "disconnect", provider: "OpenAI"}) }
                                }
                                Label { text: "Gemini · Google AI Studio"; color: "white" }
                                ChatButton { text: "Abrir proyectos de AI Studio"; onClicked: Qt.openUrlExternally("https://aistudio.google.com/projects") }
                                TextField {
                                    id: geminiKey
                                    objectName: "queryGeminiKey"
                                    Layout.fillWidth: true
                                    echoMode: TextInput.Password
                                    placeholderText: "Clave propia de Google AI Studio"
                                    maximumLength: 512
                                }
                                CheckBox {
                                    Layout.fillWidth: true
                                    checked: chat.freeGeminiConfirmed
                                    onToggled: chat.freeGeminiConfirmed = checked
                                    contentItem: Label {
                                        text: "Verifiqué que el proyecto está en nivel gratuito y SIN facturación vinculada."
                                        wrapMode: Text.Wrap; color: chat.muted; leftPadding: 32
                                    }
                                }
                                Label {
                                    Layout.fillWidth: true; wrapMode: Text.Wrap; color: chat.muted
                                    text: "La clave no permite a Trazo comprobar la facturación. Si vinculas facturación fuera de Trazo, las peticiones podrían tener coste. No se detecta ni impide ese cambio."
                                }
                                RowLayout {
                                    ChatButton {
                                        text: "Guardar clave"
                                        enabled: !!chat.ai && !chat.ai.busy && !!geminiKey.text.trim() && chat.freeGeminiConfirmed
                                        onClicked: {
                                            chat.ai.command({action: "gemini", provider: "Gemini", key: geminiKey.text, confirmed: chat.freeGeminiConfirmed})
                                            geminiKey.clear()
                                        }
                                    }
                                    ChatButton { text: "Desconectar"; enabled: !!chat.ai?.status.gemini && !chat.ai?.busy; onClicked: chat.ai.command({action: "disconnect", provider: "Gemini"}) }
                                }
                                Repeater {
                                    model: ["OpenAI", "Gemini"]
                                    delegate: RowLayout {
                                        required property string modelData
                                        ChatButton {
                                            text: "Actualizar " + modelData
                                            enabled: !!chat.ai && !chat.ai.busy && (modelData === "OpenAI" ? chat.ai.status.openai : chat.ai.status.gemini)
                                            onClicked: chat.ai.command({action: "catalog", provider: modelData})
                                        }
                                        ChatButton {
                                            text: "Revisé los límites"
                                            visible: (chat.ai?.status.blocked ?? []).includes(modelData)
                                            enabled: !chat.ai?.busy
                                            onClicked: chat.ai.command({action: "resume", provider: modelData})
                                        }
                                    }
                                }
                                ChatButton { text: "Volver al chat"; onClicked: chat.panel = "" }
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
                        }
                    }

                    GridLayout {
                        visible: chat.panel === ""
                        Layout.fillWidth: true
                        columns: chat.narrow ? 1 : 2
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
                                Layout.preferredHeight: contentItem.childrenRect.height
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

                            GridLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: composerContent.width
                                columns: chat.narrow ? 2 : 3
                                columnSpacing: 5
                                rowSpacing: 6

                                ChatButton {
                                    id: addButton
                                    objectName: "queryAddArea"
                                    Layout.row: chat.narrow ? 1 : 0
                                    Layout.column: 0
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
                                    Layout.row: 0
                                    Layout.column: chat.narrow ? 0 : 1
                                    Layout.columnSpan: chat.narrow ? 2 : 1
                                    Layout.minimumWidth: 0
                                    Layout.minimumHeight: 40
                                    Layout.fillWidth: true
                                    selectByMouse: true
                                    enabled: !chat.aiSending
                                    placeholderText: qsTr("Write a question…")
                                    Accessible.name: qsTr("Question")
                                    onTextEdited: chat.storePrompt()
                                    onAccepted: chat.sendQuestion()
                                }
                                ChatButton {
                                    objectName: "sendQueryQuestion"
                                    Layout.row: chat.narrow ? 1 : 0
                                    Layout.column: chat.narrow ? 1 : 2
                                    Layout.alignment: Qt.AlignRight
                                    text: qsTr("Send")
                                    highlighted: true
                                    enabled: !!question.text.trim() && !chat.ai?.busy
                                    onClicked: chat.sendQuestion()
                                }
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.maximumHeight: 70
                        text: chat.ai?.error || chat.aiNotice
                        visible: !!text
                        color: "#ffcf91"
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                        font.pixelSize: 12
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
                property real startRight
                property real startBottom
                onActiveChanged: if (active) {
                    startWidth = chat.width
                    startHeight = chat.height
                    startRight = chat.x + chat.width
                    startBottom = chat.y + chat.height
                } else {
                    chat.flushStream()
                    messages.requestFollowTail()
                }
                onActiveTranslationChanged: if (active && chat.parent) {
                    const maxWidth = startRight - chat.margin
                    const maxHeight = startBottom - chat.margin
                    chat.preferredWidth = Math.min(maxWidth, Math.max(chat.minimumWidth, startWidth - activeTranslation.x))
                    chat.preferredHeight = Math.min(maxHeight, Math.max(chat.minimumHeight, startHeight - activeTranslation.y))
                    chat.preferredX = startRight - chat.preferredWidth
                    chat.preferredY = startBottom - chat.preferredHeight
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
