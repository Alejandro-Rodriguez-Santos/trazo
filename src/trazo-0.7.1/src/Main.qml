import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import Trazo 1.0
import QtQml.Models

ApplicationWindow {
    id: win
    objectName: "mainWindow"
    width: 1180; height: 840
    minimumWidth: 830; minimumHeight: 580
    visible: true
    title: (backend.loaded ? (backend.dirty ? "• " : "") + backend.fileName + " — " : "") + "Trazo"
    color: "#14171c"
    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius
    readonly property var documentBackend: backend
    property string tool: "cursor"
    property string queryMode: ""
    property bool queryAddingArea: false
    property color inkColor: "#000000"
    readonly property var inkSwatches: ["#2864dc", "#000000", "#dc3e48", "#17815c", "#8b4bd2", "#e7b62d"]
    property real penWidth: 2
    property bool restoringToolStyle: false
    onToolChanged: restoreToolStyle()
    onInkColorChanged: if (!restoringToolStyle && toolHasInkColor(tool)) extra.saveToolStyle(tool, "color", inkColor.toString())
    onPenWidthChanged: if (!restoringToolStyle && toolHasStrokeWidth(tool)) extra.saveToolStyle(tool, "width", penWidth)

    function toolHasStrokeWidth(name) {
        return ["pen", "highlight", "arrow", "rectangle", "circle", "whiteout"].includes(name)
    }
    function toolHasInkColor(name) {
        return (toolHasStrokeWidth(name) && name !== "whiteout")
               || ["text_highlight", "text", "sticky"].includes(name)
    }
    function restoreToolStyle() {
        const style = extra.toolStyle(tool)
        restoringToolStyle = true
        if (toolHasInkColor(tool)) {
            const color = typeof style.color === "string" && /^#[0-9a-f]{6}$/i.test(style.color)
                          ? style.color : "#000000"
            inkColor = color
        }
        if (toolHasStrokeWidth(tool))
            penWidth = typeof style.width === "number" && style.width >= 0.5 && style.width <= 12 ? style.width : 2
        restoringToolStyle = false
    }
    property real zoom: 1
    property bool stylusOnly: false
    property var pendingForward: ({})
    function receiveLaunchRequest(request){show();raise();requestActivate();if(!request.path)return;pendingForward=request.source?request:({});requestAction("path",request.path)}
    property bool closingAllowed: false
    property string pendingAction: ""
    property string pendingPath: ""
    property real textX: 0
    property real textY: 0
    property string textId: ""
    property color textColor: inkColor
    property real textSize: 15
    onTextSizeChanged: extra.saveToolStyle("text", "size", textSize)
    property bool inlineActive: backend.inlineState.page !== undefined
    property var selectedAnnotation: ({})
    property bool figureFilled: false
    readonly property bool drawingKeys: ["pen","highlight","arrow","rectangle","circle","whiteout"].includes(tool)
    property real scrollSpeed: 3.0
    readonly property bool readerBlocked: extra.helperVisible || inlineActive || unsaved.opened || failure.opened || commands.opened || navigation.opened || selectionMenu.opened || highlightCommentDialog.opened
    readonly property bool editing: readerBlocked || queryMenu.visible || queryChat.visible || queryMode !== ""

    function beginQuerySelection(mode, addingArea) {
        queryMenu.close()
        queryAddingArea = !!addingArea
        backend.finishInline()
        touchpadMotion.running = false
        viewport.cancelFlick()
        wheelMotion.running = false
        extra.cancelRestore()
        dismissVisual()
        queryMode = mode
        reader.forceActiveFocus()
    }

    function captureVisibleQueryPage() {
        queryMenu.close()
        const visiblePage = viewport.indexAt(1, viewport.contentY + viewport.height * .3)
        const selection = backend.captureQueryImage(visiblePage >= 0 ? visiblePage : backend.page)
        if (selection.kind)
            queryChat.openSelection(selection)
    }

    function resetQuery() {
        queryMode = ""
        queryAddingArea = false
        queryMenu.close()
    }

    function openSelectionComment() {
        const selection = backend.selectedText()
        if (!selection.trim()) return
        highlightCommentDialog.annotation = ({})
        highlightCommentDialog.sourceText = selection
        highlightCommentDialog.showingPreview = false
        highlightCommentInput.text = ""
        highlightCommentDialog.open()
    }

    function editHighlightComment(annotation) {
        if (!annotation.commentEditable) return
        extra.cancelRestore()
        highlightCommentDialog.annotation = annotation
        highlightCommentDialog.sourceText = annotation.text || ""
        highlightCommentInput.text = annotation.comment || ""
        highlightCommentDialog.showingPreview = !!highlightCommentInput.text.trim()
        highlightCommentDialog.open()
    }

    function currentTextEditor() {
        if (!inlineActive) return null
        const item = viewport.itemAtIndex(backend.inlineState.page)
        return item ? item.textEditor : null
    }
    function rememberTextColor(color) {
        if (tool === "text")
            inkColor = color
        else
            extra.saveToolStyle("text", "color", color.toString())
    }
    function applyInkColor(color) {
        if (inlineActive && !backend.inlineState.sticky) {
            rememberTextColor(color)
            const editor = currentTextEditor()
            if (editor) editor.setColor(color)
            else backend.recolorInline(color)
        } else if (selectedAnnotation.id && selectedAnnotation.kind === 2) {
            inkColor = color
            backend.recolorFreeText(selectedAnnotation.page, selectedAnnotation.id, color)
            selectedAnnotation = Object.assign({}, selectedAnnotation, {color: color})
        } else {
            inkColor = color
        }
    }
    function restoreEditorFocus() {
        const editor = currentTextEditor()
        if (editor) editor.focusInput()
        else reader.forceActiveFocus()
    }

    function saveNow() {win.flushPages();if(!backend.path){picker.saveAs("notes.pdf");return false}let ok=backend.save();if(ok)extra.syncHighlights();return ok}
    function requestAction(action, path) {
        if(action==="open"||action==="path"||action==="close")extra.remember()
        win.flushPages()
        pendingAction = action; pendingPath = path || ""
        if (backend.dirty) unsaved.open()
        else finishAction()
    }
    function finishAction() {
        let action = pendingAction; pendingAction = ""
        if (action === "close") { closingAllowed = true; win.close() }
        else if (action === "open") picker.open()
        else if (action === "path") backend.openFile(pendingPath)
    }
    onClosing: function(close) {
        extra.savePosition()
        if (!closingAllowed && backend.dirty) { close.accepted = false; requestAction("close", "") }
    }
    Connections {
        target: picker
        function onSelected(path, saving) {
            if (saving) {if(backend.save(path)&&win.pendingAction){unsaved.close();win.finishAction()}}
            else {backend.openFile(path);reader.forceActiveFocus()}
        }
        function onError(message) {win.pendingForward=({}); failure.message = message; failure.open() }
    }
    Connections {
        target: backend
        function onOpened(path){win.resetQuery();win.clearSearch();if(win.pendingForward.source){let request=win.pendingForward;win.pendingForward=({});Qt.callLater(function(){let hit=backend.forwardSyncTex(request.source,request.line);if(hit.page!==undefined)extra.jump(hit)})}}
        function onPageStructureChanged(){win.resetQuery();win.clearSearch()}
        function onStructureChanged(){win.resetQuery();win.clearSearch()}
        function onSearchFinished(results){
            win.matches = results
            win.matchIndex = -1
            win.firstSearchResult()
        }
        function onError(message) {win.pendingForward=({}); failure.message = message; failure.open() }
        function onTextRequested(x,y,text,id,color,size) { backend.beginInline(backend.page,Qt.point(x,y),id,false) }
        function onInlineChanged() {
            if (backend.inlineState.page === undefined)
                Qt.callLater(function(){if(!win.editing)reader.forceActiveFocus()})
        }

    }

    function openReference(page,point,overview) {extra.reference(page,point,overview)}
    ReaderController {id:extra;objectName:"readerController";host:win;backend:win.documentBackend}
    property string navigationKind: ""
    property var navigationEntries: []
    property string navigationTitle: ""
    readonly property var filteredNavigation: {
        const query = navigationInput.text.trim().toLowerCase()
        return navigationEntries.filter(item => !query ||
            [item.text, item.detail, item.path, item.page === undefined ? "" : item.page + 1]
                .some(value => String(value ?? "").toLowerCase().includes(query)))
    }
    function captureView(){let item=viewport.itemAtIndex(backend.page);return {page:backend.page,y:item?(viewport.contentY-item.y)/item.paperHeight:0,zoom:zoom,x:viewport.contentX/Math.max(1,viewport.contentWidth)}}
    function restoreScroll(view){
        viewport.forceLayout()
        const page=Math.max(0,Math.min(backend.pageCount-1,view.page||0))
        let item=viewport.itemAtIndex(page)
        if(!item){viewport.positionViewAtIndex(page,ListView.Beginning);viewport.forceLayout();item=viewport.itemAtIndex(page)}
        if(!item)return false
        scrollBy((view.x||0)*viewport.contentWidth-viewport.contentX,item.y+(view.y||0)*item.paperHeight-viewport.contentY)
        return true
    }
    function ensureVisible(page,y){if(page!==backend.page)goPage(page);let item=viewport.itemAtIndex(page);if(item){let target=item.y+y*item.paperHeight;if(target<viewport.contentY+40||target>viewport.contentY+viewport.height-40)scrollBy(0,target-viewport.height*.4-viewport.contentY)}}
    function smartScroll(rect){viewport.contentX=rect.x*(viewport.width-32)*win.zoom}
    function refreshHelper() {
        extra.positioningHelper=true
        Qt.callLater(function(){
            helperViewport.focusTarget(extra.helperPage,extra.helperBounds)
            Qt.callLater(function(){extra.positioningHelper=false})
        })
    }
    function showNavigation(title,entries,kind){backend.finishInline();navigationTitle=title;navigationEntries=entries;navigationKind=kind;navigationInput.text="";navigationList.currentIndex=0;commands.close();navigation.open();navigationInput.forceActiveFocus()}
    function activateNavigation(){let item=filteredNavigation[navigationList.currentIndex];if(!item)return;let close=extra.activate(navigationKind,item);if(close)navigation.close()}
    property string keyPrefix: ""
    property var matches: []
    property int matchIndex: -1
    property int searchDirection: 1
    property var searchOrigin: ({page:0,y:0})
    property bool showSearchHighlights: true
    readonly property var searchShapes: {
        const pages = {}
        if (showSearchHighlights) {
            matches.forEach((hit, match) => {
                if (!pages[hit.page])
                    pages[hit.page] = []
                hit.quads.forEach(points => pages[hit.page].push({points:points, match:match}))
            })
        }
        return pages
    }
    property var gestureAnchor: null
    property int zoomSerial: 0
    property string message: ""
    function flushPages() {const editor=currentTextEditor();if(editor)editor.commit();backend.finishInline();for(let i=0;i<backend.pageCount;i++){let item=viewport.itemAtIndex(i);if(item)item.canvas.flush()}}
    function applyScroll(dx,dy) {viewport.contentX=Math.max(0,Math.min(Math.max(0,viewport.contentWidth-viewport.width),viewport.contentX+dx));viewport.contentY=Math.max(viewport.originY,Math.min(Math.max(viewport.originY,viewport.originY+viewport.contentHeight-viewport.height),viewport.contentY+dy))}
    property real wheelGoalX: 0
    property real wheelGoalY: 0
    function scrollBy(dx,dy) {
        touchpadMotion.running=false
        viewport.cancelFlick()
        ++zoomSerial
        wheelMotion.running=false
        applyScroll(dx,dy)
    }
    function smoothWheel(dx,dy) {
        if (!wheelMotion.running) {wheelGoalX=viewport.contentX;wheelGoalY=viewport.contentY}
        wheelGoalX=Math.max(0,Math.min(viewport.contentWidth-viewport.width,wheelGoalX+dx))
        wheelGoalY=Math.max(viewport.originY,Math.min(viewport.originY+viewport.contentHeight-viewport.height,wheelGoalY+dy))
        wheelMotion.running=true
    }
    FrameAnimation {
        id:wheelMotion
        onTriggered: {
            const fraction=1-Math.exp(-65*Math.min(frameTime,.05))
            const dx=win.wheelGoalX-viewport.contentX
            const dy=win.wheelGoalY-viewport.contentY
            if (Math.abs(dx)+Math.abs(dy)<.4) {
                win.applyScroll(dx,dy)
                running=false
            } else win.applyScroll(dx*fraction,dy*fraction)
        }
    }
    function goPage(n) {if(!backend.loaded)return;touchpadMotion.running=false;viewport.cancelFlick();++zoomSerial;gestureAnchor=null;wheelMotion.running=false;extra.remember();selectedAnnotation=({});flushPages();n=Math.max(0,Math.min(backend.pageCount-1,n));viewport.positionViewAtIndex(n,ListView.Beginning);backend.page=n}
    function chooseTool(t) {queryMode="";flushPages();win.selectedAnnotation=({});win.tool=t;reader.forceActiveFocus()}
    function captureZoomAnchor(x, y) {
        viewport.forceLayout()
        let page = viewport.indexAt(viewport.contentX+x,viewport.contentY+y)
        if (page < 0) page = backend.page
        const item = viewport.itemAtIndex(page)
        if (!item) return null
        return {page:page,
                x:(viewport.contentX+x-item.paperLeft)/item.paperWidth,
                y:(viewport.contentY+y-item.y)/item.paperHeight,
                px:x, py:y}
    }
    function restoreZoomAnchor(anchor) {
        if (!anchor) return
        viewport.forceLayout()
        if (!viewport.itemAtIndex(anchor.page)) {
            viewport.positionViewAtIndex(anchor.page,ListView.Beginning)
            viewport.forceLayout()
        }
        const item=viewport.itemAtIndex(anchor.page)
        if (!item) return
        const x=item.paperLeft+anchor.x*item.paperWidth-anchor.px
        const y=item.y+anchor.y*item.paperHeight-anchor.py
        applyScroll(x-viewport.contentX,y-viewport.contentY)
    }
    function changeZoom(value, anchor) {
        extra.cancelRestore()
        wheelMotion.running=false
        viewport.cancelFlick()
        zoom=Math.max(.25,Math.min(8,value))
        restoreZoomAnchor(anchor)
        const serial=++zoomSerial
        Qt.callLater(function(){if(serial===zoomSerial)win.restoreZoomAnchor(anchor)})
    }
    function resizeDocument(value, layoutWidth, anchorX, anchorY) {
        if (value===zoom && layoutWidth===viewport.layoutWidth) return
        const anchor=backend.loaded?captureZoomAnchor(anchorX,anchorY):null
        if (anchor) anchor.px=anchorX/Math.max(1,viewport.layoutWidth)*layoutWidth
        viewport.layoutWidth=layoutWidth
        changeZoom(value,anchor)
    }
    function setZoom(value, point) {
        const anchor=captureZoomAnchor(point?point.x:viewport.width/2,
                                       point?point.y:viewport.height/2)
        changeZoom(value,anchor)
    }
    function beginGestureZoom(point) {
        touchpadMotion.running=false
        extra.cancelRestore()
        wheelMotion.running=false
        viewport.cancelFlick()
        gestureAnchor=captureZoomAnchor(point.x,point.y)
    }
    function clearSearch() {
        backend.cancelSearch()
        matches = []
        matchIndex = -1
        message = ""
    }
    function showMatch(index) {
        if (!matches.length) {
            message = qsTr("No matches")
            return
        }
        matchIndex = index
        const hit = matches[index]
        goPage(hit.page)
        viewport.forceLayout()
        const item = viewport.itemAtIndex(hit.page)
        if (item) {
            const x = item.paperLeft + (hit.x + hit.width / 2) * item.paperWidth - viewport.width / 2
            const y = item.y + (hit.y + hit.height / 2) * item.paperHeight - viewport.height * .35
            scrollBy(x - viewport.contentX, y - viewport.contentY)
        }
        message = (matchIndex + 1) + " / " + matches.length
    }
    function startSearch(query, first, last, direction) {
        clearSearch()
        searchDirection = direction || 1
        searchOrigin = captureView()
        message = qsTr("Searching…")
        backend.searchDocument(query, first, last)
    }
    function firstSearchResult() {
        if (!matches.length) { message=qsTr("No matches"); return }
        let index = -1
        if (searchDirection > 0) {
            index=matches.findIndex(hit => hit.page>searchOrigin.page ||
                (hit.page===searchOrigin.page && hit.y>=searchOrigin.y-.001))
            if (index<0) index=0
        } else {
            for (let i=matches.length-1;i>=0;--i) {
                const hit=matches[i]
                if (hit.page<searchOrigin.page || (hit.page===searchOrigin.page && hit.y<searchOrigin.y-.001)) { index=i; break }
            }
            if (index<0) index=matches.length-1
        }
        showMatch(index)
    }
    function clearSelections() {
        backend.clearTextSelection()
        selectedAnnotation=({})
        for (let i=0;i<backend.pageCount;++i) {
            const item=viewport.itemAtIndex(i)
            if (item) item.canvas.clearSelection()
        }
    }
    function dismissVisual() { extra.visualScroll=false; extra.visualMark=({}); extra.visualLines=[]; extra.visualIndex=-1 }
    function findMatch(direction) {
        direction *= searchDirection
        const start = matchIndex < 0 ? (direction > 0 ? -1 : 0) : matchIndex
        showMatch(matches.length ? (start + direction + matches.length) % matches.length : 0)
    }
    function showCommands(prefix) {extra.beginRecall();extra.cancelRestore();commandInput.text=prefix||"";commandList.currentIndex=0;commands.open();commandInput.forceActiveFocus()}
    readonly property var actions: [
        {name:"open_document",label:qsTr("Open PDF"),hint:"Ctrl+O abrir"},
        {name:"write",label:qsTr("Save PDF"),hint:"Ctrl+S guardar w"},
        {name:"write_as",label:qsTr("Save as"),hint:"Ctrl+Shift+S copia"},
        {name:"quit",label:qsTr("Close"),hint:"q cerrar"},
        {name:"undo",label:qsTr("Undo"),hint:"Ctrl+Z deshacer"},
        {name:"redo",label:qsTr("Redo"),hint:"Ctrl+Shift+Z rehacer"},
        {name:"goto_page",label:qsTr("Go to page"),hint:"goto_page 12"},
        {name:"goto_beginning",label:qsTr("Beginning"),hint:"gg"},
        {name:"goto_end",label:qsTr("End"),hint:"G"},
        {name:"screen_down",label:qsTr("Scroll one screen down"),hint:"Space / PageDown"},
        {name:"screen_up",label:qsTr("Scroll one screen up"),hint:"Shift+Space / PageUp"},
        {name:"move_down",label:qsTr("Scroll down"),hint:"j / Down"},
        {name:"move_up",label:qsTr("Scroll up"),hint:"k / Up"},
        {name:"move_left",label:qsTr("Scroll left"),hint:"h / Left"},
        {name:"move_right",label:qsTr("Scroll right"),hint:"l / Right"},
        {name:"next_page",label:qsTr("Next page"),hint:"Ctrl+PageDown"},
        {name:"previous_page",label:qsTr("Previous page"),hint:"Ctrl+PageUp"},
        {name:"zoom_in",label:qsTr("Zoom in"),hint:"+"},
        {name:"zoom_out",label:qsTr("Zoom out"),hint:"-"},
        {name:"set_zoom",label:qsTr("Set zoom"),hint:"set_zoom 200"},
        {name:"fit_to_page_width",label:qsTr("Fit width"),hint:"= / F9 / Ctrl+0"},
        {name:"fit_to_page_height",label:qsTr("Fit height"),hint:"ajustar altura"},
        {name:"search",label:qsTr("Search forwards"),hint:"/ buscar"},
        {name:"search_backwards",label:qsTr("Search backwards"),hint:"? buscar hacia arriba"},
        {name:"search_results",label:qsTr("Search results"),hint:"buscar coincidencias"},
        {name:"toggle_search_highlights",label:qsTr("Toggle search highlights"),hint:"resaltar búsqueda"},
        {name:"next_item",label:qsTr("Next match"),hint:"n"},
        {name:"previous_item",label:qsTr("Previous match"),hint:"N"},
        {name:"pen",label:qsTr("Pen"),hint:"p dibujar"},
        {name:"highlighter",label:qsTr("Handwritten highlighter"),hint:"H rotulador mano"},
        {name:"text_highlighter",label:qsTr("Text highlighter (cursor)"),hint:"resaltar seleccionar texto cursor"},
        {name:"highlight_selection",label:qsTr("Highlight selected text"),hint:"Ctrl+Shift+H resaltar texto"},
        {name:"eraser",label:qsTr("Eraser"),hint:"E goma"},
        {name:"add_text",label:qsTr("Add text"),hint:"t escribir texto"},
        {name:"select_text",label:qsTr("Cursor / select text"),hint:"c / V cursor seleccionar"},
        {name:"cursor",label:qsTr("Cursor"),hint:"seleccionar mover editar"},
        {name:"sticky_note",label:qsTr("Sticky note"),hint:"nota adhesiva"},
        {name:"add_page_blank",label:qsTr("Add blank PDF page"),hint:"hoja blanca"},
        {name:"add_page_grid",label:qsTr("Add grid PDF page"),hint:"hoja cuadriculada"},
        {name:"add_page_ruled",label:qsTr("Add ruled PDF page"),hint:"hoja rayada"},
        {name:"figures",label:qsTr("Figures"),hint:"A / R / Shift+I"},
        {name:"arrow",label:qsTr("Arrow"),hint:"A"},
        {name:"rectangle",label:qsTr("Rectangle"),hint:"R"},
        {name:"circle",label:qsTr("Circle"),hint:"Shift+I"},
        {name:"select_ink_lasso",label:qsTr("Lasso selection"),hint:"Ctrl+Alt+L"},
        {name:"select_ink_rectangle",label:qsTr("Rectangular selection"),hint:"Ctrl+Alt+R"},
        {name:"delete_selection",label:qsTr("Delete selection"),hint:"Delete"},
        {name:"set_text_size",label:qsTr("Text size"),hint:"set_text_size 4"},
        {name:"whiteout",label:qsTr("White eraser"),hint:"cobertura blanca"},
        {name:"set_scroll_speed",label:qsTr("Scroll sensitivity"),hint:"set_scroll_speed 3"},
        {name:"underline",label:qsTr("Underline"),hint:"Ctrl+U subrayar"},
        {name:"copy",label:qsTr("Copy selection"),hint:"Ctrl+C copiar"},
        {name:"hand",label:qsTr("Hand"),hint:"V navegar"},
        {name:"toggle_draw",label:qsTr("Drawing tools"),hint:"Tab lápiz paleta"},
        {name:"toggle_stylus_only",label:qsTr("Stylus only"),hint:"rechazo tacto"},
        {name:"color_palette",label:qsTr("Ink colors"),hint:"C / Shift+C"},
        {name:"set_color",label:qsTr("Ink color"),hint:"set_color #2864dc"},
        {name:"set_pen_width",label:qsTr("Stroke width"),hint:"set_pen_width 2"},
        {name:"toggle_fullscreen",label:qsTr("Fullscreen"),hint:"F11"}
    ].concat(extra.actionDefinitions.map(a=>({name:a[0],label:qsTr(a[1]),hint:a[2]}))).concat(Object.keys(extra.data.commands||{}).map(name=>({name:name,label:qsTr("Custom command"),hint:extra.data.commands[name]})))
    readonly property var filteredActions: {
        const q=commandInput.text.trim().toLowerCase().split(/\s+/)[0]
        return actions.filter(a=>!q||(a.name+" "+a.label+" "+a.hint).toLowerCase().includes(q))
    }
    function executeCommand(line) {
        extra.cancelRestore()
        const words=line.trim().replace(/^:/,"").split(/\s+/);let name=words.shift();const arg=words.join(" ");message=""
        if (/^\d+$/.test(name) && !arg)
            return executeCommand("goto_page "+name)
        const aliases={w:"write",q:"quit",wq:"write_quit",open:"open_document",save:"write",zoom:"set_zoom"};name=aliases[name]||name
        switch(name){
        case "open_document":if(arg)requestAction("path",arg);else requestAction("open","");break
        case "write":saveNow();break
        case "write_as":if(arg)backend.save(arg);else picker.saveAs(backend.fileName);break
        case "write_quit":if(saveNow())requestAction("close","");break
        case "quit":requestAction("close","");break
        case "undo":flushPages();clearSelections();backend.undo();break
        case "redo":clearSelections();backend.redo();break
        case "goto_page":if(!/^\d+$/.test(arg)||Number(arg)<1||Number(arg)>backend.pageCount){message=qsTr("Enter a valid page number");return false}goPage(Number(arg)-1);break
        case "goto_beginning":goPage(0);break
        case "goto_end":goPage(backend.pageCount-1);viewport.contentY=viewport.originY+viewport.contentHeight-viewport.height;break
        case "screen_down":scrollBy(0,viewport.height*.9);break
        case "screen_up":scrollBy(0,-viewport.height*.9);break
        case "move_down":scrollBy(0,60);break
        case "move_up":scrollBy(0,-60);break
        case "move_left":scrollBy(-60,0);break
        case "move_right":scrollBy(60,0);break
        case "next_page":goPage(backend.page+1);break
        case "previous_page":goPage(backend.page-1);break
        case "zoom_in":setZoom(zoom*1.2);break
        case "zoom_out":setZoom(zoom/1.2);break
        case "set_zoom":if(!Number(arg)||Number(arg)<25||Number(arg)>800){message=qsTr("Zoom: 25–800");return false}setZoom(Number(arg)/100);break
        case "fit_to_page_width":setZoom(1);viewport.contentX=0;break
        case "fit_to_page_height":setZoom(viewport.height/((viewport.width-32)*backend.pageSize.height/backend.pageSize.width));break
        case "search":case "search_backwards":
            if(!arg){message=qsTr("Enter search text");return false}
            extra.search(arg,false,name==="search_backwards"?-1:1)
            break
        case "search_results":showNavigation(qsTr("Search results"),matches.map((hit,index)=>Object.assign({index:index},hit)),"search");break
        case "toggle_search_highlights":showSearchHighlights=!showSearchHighlights;break
        case "next_match":case "next_item":findMatch(1);break
        case "previous_match":case "previous_item":findMatch(-1);break
        case "pen":chooseTool("pen");break
        case "highlighter":chooseTool("highlight");break
        case "text_highlighter":chooseTool("text_highlight");break
        case "highlight_selection":backend.highlightSelection(inkColor);break
        case "eraser":chooseTool("eraser");break
        case "add_text":chooseTool("text");break
        case "select_text":chooseTool("cursor");break
        case "sticky_note":chooseTool("sticky");break
        case "add_page_blank":backend.addTemplate("blank");goPage(backend.page);break
        case "add_page_grid":backend.addTemplate("grid");goPage(backend.page);break
        case "add_page_ruled":backend.addTemplate("ruled");goPage(backend.page);break
        case "figures":figureOptions.open();break
        case "arrow":case "rectangle":case "circle":chooseTool(name);break
        case "select_ink_lasso":chooseTool("lasso");break
        case "select_ink_rectangle":chooseTool("box_select");break
        case "delete_selection": {
            if(selectedAnnotation.id) backend.deleteAnnotation(selectedAnnotation.page,selectedAnnotation.id)
            else {const item=viewport.itemAtIndex(backend.page);if(item)item.canvas.deleteSelection()}
            selectedAnnotation=({})
            break
        }
        case "set_text_size":
            if(!Number(arg)||Number(arg)<2||Number(arg)>144){message=qsTr("Text size: 2–144 pt");return false}
            textSize=Number(arg)
            if (inlineActive && !backend.inlineState.sticky) {
                const item=viewport.itemAtIndex(backend.inlineState.page)
                if(item) item.textEditor.setSize(textSize)
            }
            break
        case "whiteout":chooseTool("whiteout");break
        case "set_scroll_speed":if(!Number(arg)||Number(arg)<.25||Number(arg)>10){message="0.25–10";return false}scrollSpeed=Number(arg);extra.settings();break
        case "hand":chooseTool("hand");break
        case "cursor":chooseTool("cursor");break
        case "underline":backend.underlineSelection(inkColor);break
        case "copy":backend.copySelection();break
        case "toggle_draw":dock.visible=!dock.visible;break
        case "toggle_stylus_only":stylusOnly=!stylusOnly;break
        case "color_palette":toolOptions.open();break
        case "set_color":if(!/^#[0-9a-fA-F]{6}$/.test(arg)){message=qsTr("Use a color such as #2864dc");return false}applyInkColor(arg);break
        case "set_pen_width":if(!Number(arg)||Number(arg)<.5||Number(arg)>12){message=qsTr("Width: 0.5–12 pt");return false}penWidth=Number(arg);break
        case "toggle_fullscreen":if(visibility===Window.FullScreen)showNormal();else showFullScreen();break
        default:let handled=extra.execute(name,arg);if(handled===null){message=qsTr("Unknown command");return false}return handled
        }return true
    }
    function runCommand(command){
        if(!executeCommand(command))return false
        extra.recordCommand(command)
        return true
    }
    function acceptCommand() {
        const text=commandInput.text.trim();const name=text.split(/\s+/)[0];const exact=actions.some(a=>a.name===name)||["w","q","wq","open","save","zoom"].includes(name)
        const selected=filteredActions[commandList.currentIndex]
        if (/^\d+$/.test(text)) {if(runCommand(text))commands.close()}
        else if(exact&&text.includes(" ")){if(runCommand(text))commands.close()}
        else if(selected){if(["goto_page","set_zoom","search","search_backwards","set_text_size","set_color","set_pen_width","set_scroll_speed","set_ruler_mode","set_mark","goto_mark","add_bookmark","add_highlight","set_select_highlight_type","chapter_search","external_search","set_search_engine","set_custom_colors","set_inverse_search_command","export","import","execute","define_command","execute_predefined_command","bind"].includes(selected.name)){commandInput.text=selected.name+" ";return}if(runCommand(selected.name))commands.close()}
        else if(runCommand(text))commands.close()
    }
    Shortcut {sequences:[StandardKey.Open];enabled:!win.editing&&!extra.bindings["Ctrl+O"];onActivated:win.requestAction("open","")}
    Shortcut {sequences:[StandardKey.Save];enabled:!win.editing&&!extra.bindings["Ctrl+S"];onActivated:win.saveNow()}
    Shortcut {sequences:[StandardKey.SaveAs];enabled:!win.editing&&!extra.bindings["Ctrl+Shift+S"];onActivated:picker.saveAs(backend.fileName)}
    Shortcut {sequences:[StandardKey.Undo];enabled:!win.editing&&!extra.bindings["Ctrl+Z"];onActivated:win.executeCommand("undo")}
    Shortcut {sequence:"Ctrl+Shift+Z";enabled:!win.editing&&!extra.bindings["Ctrl+Shift+Z"];onActivated:win.executeCommand("redo")}
    Shortcut {sequence:"Ctrl+C";enabled:!win.editing&&!extra.bindings["Ctrl+C"];onActivated:backend.copySelection()}
    Shortcut {
        sequences: [StandardKey.Paste]
        enabled: backend.loaded && !win.editing && !extra.bindings["Ctrl+V"]
        onActivated: {
            const visiblePage = viewport.indexAt(1, viewport.contentY + viewport.height * .3)
            const page = visiblePage >= 0 ? visiblePage : backend.page
            const item = viewport.itemAtIndex(page)
            if (!item)
                return
            const left = Math.max(viewport.contentX, item.paperLeft)
            const right = Math.min(viewport.contentX + viewport.width, item.paperLeft + item.paperWidth)
            const top = Math.max(viewport.contentY, item.y)
            const bottom = Math.min(viewport.contentY + viewport.height, item.y + item.paperHeight)
            const center = Qt.point(((left + right) / 2 - item.paperLeft) / item.paperWidth,
                                    ((top + bottom) / 2 - item.y) / item.paperHeight)
            item.canvas.flush()
            backend.pasteClipboardImage(page, center)
        }
    }
    Shortcut {sequence:"Ctrl+U";enabled:!win.editing&&!extra.bindings["Ctrl+U"];onActivated:backend.underlineSelection(win.inkColor)}
    Shortcut {sequences:["Ctrl++","Ctrl+="];enabled:!win.editing;onActivated:win.executeCommand("zoom_in")}
    Shortcut {sequence:"Ctrl+-";enabled:!win.editing&&!extra.bindings["Ctrl+-"];onActivated:win.executeCommand("zoom_out")}
    Shortcut {sequences:["Ctrl+0","F9"];enabled:!win.editing;onActivated:win.executeCommand("fit_to_page_width")}
    Shortcut {sequence:"Ctrl+PgDown";enabled:!win.editing&&!extra.bindings["Ctrl+PgDown"];onActivated:win.goPage(backend.page+1)}
    Shortcut {sequence:"Ctrl+PgUp";enabled:!win.editing&&!extra.bindings["Ctrl+PgUp"];onActivated:win.goPage(backend.page-1)}
    Instantiator {
        model: [{key:"A",tool:"arrow"}, {key:"R",tool:"rectangle"}, {key:"F",tool:"pen"},
                {key:"H",tool:"highlight"}, {key:"V",tool:"cursor"}]
        delegate: Shortcut {
            required property var modelData
            sequences: [modelData.key, "Shift+" + modelData.key]
            enabled: !win.editing && !win.keyPrefix && !extra.pendingKey
                     && !extra.bindings[modelData.key] && !extra.bindings["Shift+" + modelData.key]
                     && (win.drawingKeys || figureOptions.opened)
            onActivated: { win.chooseTool(modelData.tool); figureOptions.close() }
        }
    }
    Shortcut {
        sequence: "Shift+I"
        enabled: figureOptions.opened && !win.editing
        onActivated: {
            if (!win.runReaderKeyBinding("Shift+I")) win.chooseTool("circle")
            figureOptions.close()
        }
    }
    Instantiator {
        model: Object.keys(extra.bindings).filter(key => !win.isReaderKeyBinding(key))
        delegate: Shortcut {
            required property string modelData
            sequence: modelData
            context: Qt.ApplicationShortcut
            enabled: !win.editing
            onActivated: win.executeCommand(extra.bindings[modelData])
        }
    }

    function isReaderKeyBinding(sequence) {
        return /^(?:Shift\+)?[CPT]$|^Shift\+I$/i.test(sequence)
    }
    function runReaderKeyBinding(sequence) {
        const keys = Object.keys(extra.bindings)
        const binding = keys.find(key => key.toLowerCase() === sequence.toLowerCase())
        if (!binding) return false
        executeCommand(extra.bindings[binding])
        return true
    }

    Shortcut {sequence:"Alt+T";enabled:!win.editing&&!extra.bindings["Alt+T"];onActivated:extra.execute("goto_toc","")}
    Shortcut {sequence:"Alt+P";enabled:!win.editing&&!extra.bindings["Alt+P"];onActivated:extra.execute("portal","")}
    Shortcut {sequence:"Ctrl+]";enabled:!win.editing&&!extra.bindings["Ctrl+]"];onActivated:extra.execute("goto_definition","")}
    Shortcut {sequence:"Ctrl+T";enabled:!win.editing&&!extra.bindings["Ctrl+T"];onActivated:extra.execute("new_window","")}
    Shortcut {sequence:"Ctrl+W";enabled:!win.editing&&!extra.bindings["Ctrl+W"];onActivated:win.requestAction("close","")}
    Shortcut {sequence:"Ctrl+Shift+O";enabled:!win.editing&&!extra.bindings["Ctrl+Shift+O"];onActivated:extra.execute("open_document_embedded_from_current_path","")}
    Shortcut {sequence:"Ctrl+Left";enabled:!win.editing&&!extra.bindings["Ctrl+Left"];onActivated:extra.execute("prev_state","")}
    Shortcut {sequence:"Ctrl+Right";enabled:!win.editing&&!extra.bindings["Ctrl+Right"];onActivated:extra.execute("next_state","")}
    Shortcut {sequence:"Ctrl+Alt+L";enabled:!win.editing&&!extra.bindings["Ctrl+Alt+L"];onActivated:win.executeCommand("select_ink_lasso")}
    Shortcut {sequence:"Ctrl+Alt+R";enabled:!win.editing&&!extra.bindings["Ctrl+Alt+R"];onActivated:win.executeCommand("select_ink_rectangle")}
    Shortcut {sequence:"Ctrl+F";enabled:!win.editing&&!extra.bindings["Ctrl+F"];onActivated:win.showCommands("search ")}
    Shortcut {sequence:"Ctrl+Shift+H";enabled:!win.editing&&!extra.bindings["Ctrl+Shift+H"];onActivated:win.executeCommand("highlight_selection")}
    Shortcut {sequence:":";enabled:!win.editing;onActivated:win.showCommands("")}
    Shortcut {sequence:"Tab";enabled:!win.editing&&!extra.bindings["Tab"];onActivated:dock.visible=!dock.visible}
    Shortcut {sequence:"F11";enabled:!win.editing&&!extra.bindings["F11"];onActivated:win.executeCommand("toggle_fullscreen")}
    Item {
        id:reader;objectName:"reader";anchors.fill:parent;focus:true
        Keys.onPressed:function(event){
            if (event.key === Qt.Key_Escape && win.queryMode) {
                win.queryMode = ""
                if (win.queryAddingArea) {
                    win.queryAddingArea = false
                    queryChat.open()
                }
                event.accepted = true
                return
            }
            if(win.editing)return
            extra.cancelRestore()
            let t=event.text;if(event.modifiers&Qt.ShiftModifier)t=t.toUpperCase()
            if(event.key===Qt.Key_Escape){toolOptions.close();selectionOptions.close();win.dismissVisual();win.clearSelections();extra.helperVisible=false;win.tool="cursor";win.clearSearch();keyPrefix="";event.accepted=true;return}
            if ((event.modifiers & ~Qt.ShiftModifier) === 0) {
                const key = (event.modifiers & Qt.ShiftModifier ? "Shift+" : "") + t.toUpperCase()
                if (win.isReaderKeyBinding(key) && !keyPrefix && !extra.pendingKey) {
                    if (win.runReaderKeyBinding(key)) {
                        event.accepted = true
                        return
                    }
                    const tools = { t: "text", T: "text", p: "pen", c: "cursor", I: "circle" }
                    if (tools[t] || t === "C") {
                        if (t === "C") toolOptions.open()
                        else win.chooseTool(tools[t])
                        event.accepted = true
                        return
                    }
                }
            }
            if(extra.handleKey(t,event.key,event.modifiers)){event.accepted=true;return}
            if(t===":"){win.showCommands("");event.accepted=true;return}
            if(t==="/"||t==="?"||event.key===Qt.Key_Question){win.showCommands((t==="?"||event.key===Qt.Key_Question)?"search_backwards ":"search ");event.accepted=true;return}
            if(t==="g"){if(keyPrefix.endsWith("g")){if(!(parseInt(keyPrefix)))goPage(0);else goPage(parseInt(keyPrefix)-1);keyPrefix=""}else keyPrefix+="g";event.accepted=true;return}
            if(event.key===Qt.Key_Delete){win.executeCommand("delete_selection");event.accepted=true;return}
            if((event.key===Qt.Key_Return||event.key===Qt.Key_Enter)&&selectedAnnotation.id&&(selectedAnnotation.kind===2||selectedAnnotation.kind===0)){backend.beginInline(selectedAnnotation.page,Qt.point(selectedAnnotation.rect.x,selectedAnnotation.rect.y),selectedAnnotation.id,selectedAnnotation.kind===0);event.accepted=true;return}
            if(["arrow","rectangle","circle","pen","highlight"].includes(tool)&&/^[1-8]$/.test(t)){applyInkColor(["#ef4444","#f59e0b","#e7c844","#17815c","#2864dc","#8b4bd2","#000000","#ffffff"][Number(t)-1]);event.accepted=true;return}
            if(/^[0-9]$/.test(t)){keyPrefix+=t;event.accepted=true;return}
            const map={j:"move_down",k:"move_up",h:"move_left",l:"move_right",G:"goto_end",n:"next_match",N:"previous_match",F:"pen",H:"highlighter",R:"rectangle",A:"arrow",V:"select_text",q:"quit","+":"zoom_in","-":"zoom_out","=":"fit_to_page_width"}
            let command=map[t]
            if(event.key===Qt.Key_Down)command="move_down";if(event.key===Qt.Key_Up)command="move_up"
            if(event.key===Qt.Key_Left)command="move_left";if(event.key===Qt.Key_Right)command="move_right"
            if(event.key===Qt.Key_PageDown||event.key===Qt.Key_Space)command=extra.presentation?((event.modifiers&Qt.ShiftModifier)?"previous_page":"next_page"):((event.modifiers&Qt.ShiftModifier)?"screen_up":"screen_down")
            if(event.key===Qt.Key_PageUp)command=extra.presentation?"previous_page":"screen_up"
            if(t==="?"){showCommands("");event.accepted=true;return}
            if(["ellipse","rectangle","line","arrow","marker"].includes(command)){chooseTool(command);event.accepted=true;return}
            if(command){let count=Math.min(100,parseInt(keyPrefix)||1);keyPrefix="";for(let i=0;i<count;i++)executeCommand(command);event.accepted=true}
        }
        ListView {
            id:viewport;objectName:"viewport";anchors.fill:parent;clip:true
            model:backend.pageCount;spacing:12;cacheBuffer:256
            property real layoutWidth: width
            readonly property real paperWidth: Math.max(200,layoutWidth-32)*win.zoom
            contentWidth:Math.max(width,paperWidth+32)
            onWidthChanged: win.resizeDocument(win.zoom, width, layoutWidth / 2, height / 2)
            boundsBehavior:Flickable.StopAtBounds
            interactive:true
            flickableDirection:Flickable.HorizontalAndVerticalFlick
            onDraggingChanged:if(dragging){wheelMotion.running=false;touchpadMotion.running=false}
            acceptedButtons:win.tool==="hand"&&!win.queryMode?(Qt.LeftButton|Qt.MiddleButton):Qt.MiddleButton
            onContentYChanged:{let n=indexAt(1,contentY+height*.3);if(n>=0)backend.page=n;extra.followPortals();extra.viewChanged()}
            onContentXChanged:extra.viewChanged()
            ScrollBar.vertical:ScrollBar{policy:extra.scrollbars?ScrollBar.AsNeeded:ScrollBar.AlwaysOff}
            ScrollBar.horizontal:ScrollBar{policy:extra.scrollbars?ScrollBar.AsNeeded:ScrollBar.AlwaysOff}
            delegate:Item{
                required property int index
                property alias canvas:pageCanvas
                property alias textEditor:placedEditor
                property real paperWidth:viewport.paperWidth
                property real paperLeft:Math.max(16,(width-paperWidth)/2)
                property var pageSize:{let path=backend.path;let revision=backend.geometryRevision;return backend.pageSizeAt(index)}
                property real paperHeight:paperWidth*pageSize.height/pageSize.width
                width:viewport.contentWidth;height:paperHeight
                Rectangle { x:parent.paperLeft; width:parent.paperWidth; height:parent.paperHeight; color:"white" }
                PdfRaster {
                    id: pageRaster
                    backend:win.documentBackend
                    pageIndex:index
                    x:pageCanvas.x; y:pageCanvas.y
                    width:pageCanvas.width; height:pageCanvas.height
                    pagePixels:pageCanvas.pagePixels
                    viewOffset:pageCanvas.viewOffset
                }
                PdfCanvas{
                    id:pageCanvas;objectName:"canvas";backend:win.documentBackend;pageIndex:index;drawBackground:false
                    tool:win.queryMode || win.tool;inkColor:win.inkColor;penWidth:win.penWidth;stylusOnly:win.stylusOnly;figureStyle:0;figureFilled:win.figureFilled
                    enabled:!unsaved.opened&&!failure.opened&&!commands.opened&&!navigation.opened&&!toolOptions.opened&&!figureOptions.opened&&!pageOptions.opened&&!highlightOptions.opened&&!eraserOptions.opened&&!selectionOptions.opened&&!queryMenu.visible&&!queryChat.visible
                    exclusion:dock.visible?Qt.rect(dock.x, dock.y,dock.width,dock.height):Qt.rect(0,0,0,0)
                    pagePixels:Qt.size(parent.paperWidth,parent.paperHeight)
                    width:Math.min(parent.paperWidth,viewport.width+512);height:Math.min(parent.paperHeight,viewport.height+512)
                    viewOffset:Qt.point(cropOffset(viewport.contentX-parent.paperLeft,parent.paperWidth-width),
                                        cropOffset(viewport.contentY-parent.y,parent.paperHeight-height))
                    function cropOffset(visibleStart, limit) {
                        return Math.max(0, Math.min(limit, Math.floor((visibleStart-128)/192)*192))
                    }
                    x:parent.paperLeft+viewOffset.x;y:viewOffset.y
                    onAnnotationSelected:function(item){extra.cancelRestore();win.selectedAnnotation=item}
                    onTextSelected:if(extra.autoHighlight)extra.highlight(extra.highlightType)
                    onQuerySelected: function(selection) {
                        if (!win.queryMode) return
                        win.queryMode = ""
                        win.queryAddingArea = false
                        queryChat.openSelection(selection)
                    }
                    onDocumentPressed:{touchpadMotion.running=false;win.dismissVisual()}
                    onInkSelected:function(count){win.message=count?qsTr("%1 annotations selected").arg(count):""}
                    onInlineRequested:function(page,point,id,sticky){extra.cancelRestore();backend.beginInline(page,point,id,sticky,win.inkColor,win.textSize)}
                    onHighlightCommentRequested: function(item) { win.editHighlightComment(item) }
                    onSelectionMenuRequested: function(position) {
                        const point = pageCanvas.mapToItem(selectionMenu.parent, position.x, position.y)
                        selectionMenu.showAt(point)
                    }
                    onReferenceRequested:function(page,point,overview){win.openReference(page,point,overview)}
                    Rectangle{visible:extra.visualMark.page===index;property rect line:extra.visualMark.rect||Qt.rect(0,0,0,0);x:line.x*pageCanvas.pagePixels.width-pageCanvas.viewOffset.x;y:(line.y+(extra.rulerBox?0:line.height))*pageCanvas.pagePixels.height-pageCanvas.viewOffset.y;width:line.width*pageCanvas.pagePixels.width;height:extra.rulerBox?line.height*pageCanvas.pagePixels.height:2;color:"#504d98ff";border.color:extra.rulerBox?"#6071b8ff":"transparent"}
                    Repeater {
                        model: win.searchShapes[index] || []
                        Shape {
                            id: matchShape
                            anchors.fill: parent
                            required property var modelData
                            readonly property bool active: modelData.match === win.matchIndex
                            function px(point) { return point.x * pageCanvas.pagePixels.width - pageCanvas.viewOffset.x }
                            function py(point) { return point.y * pageCanvas.pagePixels.height - pageCanvas.viewOffset.y }
                            ShapePath {
                                fillColor: matchShape.active ? "#aaffba29" : "#55ffe24b"
                                strokeColor: matchShape.active ? "#df9b20" : "transparent"
                                strokeWidth: 1.5
                                startX: matchShape.px(matchShape.modelData.points[0])
                                startY: matchShape.py(matchShape.modelData.points[0])
                                PathLine { x: matchShape.px(matchShape.modelData.points[1]); y: matchShape.py(matchShape.modelData.points[1]) }
                                PathLine { x: matchShape.px(matchShape.modelData.points[2]); y: matchShape.py(matchShape.modelData.points[2]) }
                                PathLine { x: matchShape.px(matchShape.modelData.points[3]); y: matchShape.py(matchShape.modelData.points[3]) }
                                PathLine { x: matchShape.px(matchShape.modelData.points[0]); y: matchShape.py(matchShape.modelData.points[0]) }
                            }
                        }
                    }
                    StickyNoteHover {
                        anchors.fill:parent
                        document:win.documentBackend
                        page:index
                        paperSize:pageCanvas.pagePixels
                        offset:pageCanvas.viewOffset
                        suppressed:win.editing
                    }
                    PlacedTextEditor {
                        id:placedEditor
                        editorBackend:win.documentBackend
                        state:backend.inlineState.page===index?backend.inlineState:({})
                        pdfTextHidden:pageRaster.inlineSession===state.session
                        holdFocus:toolOptions.visible||commands.visible
                        colors: win.inkSwatches
                        onSizeEdited:function(size){win.textSize=size}
                        onColorEdited: function(color) { win.rememberTextColor(color) }
                        pageWidth:pageCanvas.pagePixels.width;pageHeight:pageCanvas.pagePixels.height;pagePointWidth:backend.pageSizeAt(index).width;offset:pageCanvas.viewOffset
                    }
                    Rectangle {
                        visible:win.selectedAnnotation.page===index&&win.selectedAnnotation.id&&!win.inlineActive&&!win.queryMode&&!queryChat.visible
                        property rect markRect:win.selectedAnnotation.rect||Qt.rect(0,0,0,0)
                        x:markRect.x*pageCanvas.pagePixels.width-pageCanvas.viewOffset.x;y:markRect.y*pageCanvas.pagePixels.height-pageCanvas.viewOffset.y
                        width:markRect.width*pageCanvas.pagePixels.width;height:markRect.height*pageCanvas.pagePixels.height
                        color:"transparent";border.color:"#4c8de8";border.width:1
                        Rectangle{anchors.right:parent.right;anchors.bottom:parent.bottom;width:10;height:10;color:"#4c8de8"
                            MouseArea{anchors.fill:parent;cursorShape:Qt.SizeFDiagCursor;preventStealing:true;property point start;property rect original
                                onPressed:function(event){start=mapToItem(pageCanvas,event.x,event.y);original=parent.parent.markRect}
                                onPositionChanged:function(event){if(pressed){let p=mapToItem(pageCanvas,event.x,event.y);let r=Qt.rect(original.x,original.y,Math.max(.02,original.width+(p.x-start.x)/pageCanvas.pagePixels.width),Math.max(.02,original.height+(p.y-start.y)/pageCanvas.pagePixels.height));win.selectedAnnotation=Object.assign({},win.selectedAnnotation,{rect:r})}}
                                onReleased:backend.moveAnnotation(index,win.selectedAnnotation.id,win.selectedAnnotation.rect)
                            }
                        }
                    }

                }
            }
            PinchHandler {
                target:null
                acceptedDevices:PointerDevice.TouchScreen
                property real initial:1
                onActiveChanged: {
                    if(active){initial=win.zoom;win.beginGestureZoom(centroid.position)}
                    else win.gestureAnchor=null
                }
                onActiveScaleChanged:if(active)win.changeZoom(initial*Math.pow(activeScale,.5),win.gestureAnchor)
            }
        }
        Column{anchors.centerIn:parent;visible:!backend.loaded;spacing:14
            Label{text:"trazo";font.pixelSize:36;color:"#a4adba"}
            Label{text:qsTr("Press : for commands, or Ctrl+O to open a PDF");color:"#7e8898";font.pixelSize:13}
        }
        DropArea{anchors.fill:parent;onDropped:function(drop){if(drop.hasUrls)win.requestAction("path",drop.urls[0])}}
    }
    KineticScroll {
        id:touchpadMotion
        objectName:"touchpadMotion"
        onMoved:function(delta){win.applyScroll(extra.horizontalLock?0:delta.x,delta.y)}
    }
    TrackpadInput {
        surface:viewport
        excludedItem: queryChat.visible ? queryChat.background : null
        enabled: backend.loaded && !win.readerBlocked && !queryMenu.visible
        onScrollStarted:{touchpadMotion.running=false;viewport.cancelFlick();wheelMotion.running=false}
        onScrollEnded:function(velocity){if(!extra.visualScroll)touchpadMotion.coast(Qt.point(velocity.x*win.scrollSpeed,velocity.y*win.scrollSpeed))}
        onZoomStarted:function(point){win.beginGestureZoom(point)}
        onZoomed:function(factor,point){win.changeZoom(win.zoom*factor,win.gestureAnchor)}
        onZoomEnded:win.gestureAnchor=null
        onScrolled:function(delta,precise){
            extra.cancelRestore()
            if(extra.visualScroll)extra.moveVisual(delta.y>0?1:-1)
            else if(precise)win.scrollBy(extra.horizontalLock?0:delta.x*win.scrollSpeed,delta.y*win.scrollSpeed)
            else win.smoothWheel(extra.horizontalLock?0:delta.x*win.scrollSpeed,delta.y*win.scrollSpeed)
        }
    }
    ToolButton {
        id: queryButton
        objectName: "queryButton"
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 22
        width: 46
        height: 46
        visible: backend.loaded && !extra.presentation && !queryChat.visible && !win.queryMode
        enabled: !win.readerBlocked
        text: "?"
        font.pixelSize: 23
        Accessible.name: qsTr("Ask about the PDF")
        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        background: Rectangle {
            radius: width / 2
            color: queryButton.hovered ? "#343e4c" : "#ed20252c"
            border.color: "#414955"
        }
        onClicked: {
            if (queryMenu.visible) queryMenu.close()
            else queryMenu.open()
        }
    }
    Popup {
        id: queryMenu
        objectName: "queryMenu"
        x: queryButton.x + queryButton.width - width
        y: queryButton.y - height - 8
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        exit: Transition {}
        contentItem: ColumnLayout {
            spacing: 0
            Button {
                id: queryRegionChoice
                objectName: "queryRegionChoice"
                Layout.fillWidth: true
                text: qsTr("Select area")
                flat: true
                onClicked: win.beginQuerySelection("query_region")
            }
            Button {
                objectName: "queryTextChoice"
                Layout.fillWidth: true
                text: qsTr("Select text")
                flat: true
                onClicked: win.beginQuerySelection("query_text")
            }
            Button {
                objectName: "queryPageChoice"
                Layout.fillWidth: true
                text: qsTr("Select entire page")
                flat: true
                onClicked: win.captureVisibleQueryPage()
            }
            Button {
                objectName: "queryReopenChoice"
                Layout.fillWidth: true
                text: qsTr("Open chat")
                flat: true
                onClicked: {
                    queryMenu.close()
                    queryChat.open()
                }
            }
        }
        onOpened: queryRegionChoice.forceActiveFocus()
        onClosed: if (!queryChat.visible) win.restoreEditorFocus()
    }
    FloatingQueryChat {
        id: queryChat
        backend: win.documentBackend
        accent: theme.accent
        accentForeground: theme.accentForeground
        onRequestArea: win.beginQuerySelection("query_region", true)
        onClosed: win.restoreEditorFocus()
    }
    Rectangle {
        id:dock;objectName:"palette";property bool collapsed:false
        opacity:commands.opened||navigation.opened||extra.presentation||extra.helperVisible?0:1;enabled:!commands.opened&&!navigation.opened&&!extra.presentation&&!extra.helperVisible&&!queryChat.visible&&!queryMenu.visible&&!win.queryMode
        anchors.horizontalCenter:parent.horizontalCenter;anchors.bottom:parent.bottom;anchors.bottomMargin:22
        width:466;height:46;radius:23;color:"#ed20252c";border.color:"#414955"
        Row{
            anchors.centerIn:parent;spacing:0
            Repeater {
                model: [
                    {key:"cursor", source:"qrc:/cursor.svg", label:qsTr("Cursor / select text")},
                    {key:"hand", source:"qrc:/hand.svg", label:qsTr("Hand")},
                    {key:"pen", text:"✎", label:qsTr("Pen")},
                    {key:"highlight", source:"qrc:/highlight.svg", label:qsTr("Highlight tools")},
                    {key:"eraser", text:"⌫", label:qsTr("Eraser")},
                    {key:"selection", text:"⬚", label:qsTr("Select annotations")},
                    {key:"text", text:"T", label:qsTr("Add text")},
                    {key:"sticky", source:"qrc:/sticky.svg", label:qsTr("Sticky note")}
                ]
                ToolButton {
                    required property var modelData
                    objectName:"tool_"+modelData.key
                    width:42
                    height:42
                    text:modelData.text ?? ""
                    icon.source:modelData.source ?? ""
                    icon.color:checked?theme.accent:"#dce4ee"
                    font.pixelSize:20
                    checked:win.tool===modelData.key
                            ||(modelData.key==="highlight"&&win.tool==="text_highlight")
                            ||(modelData.key==="eraser"&&win.tool==="whiteout")
                            ||(modelData.key==="selection"&&(win.tool==="lasso"||win.tool==="box_select"))
                    checkable:true
                    onClicked:modelData.key==="highlight"?highlightOptions.open()
                              :modelData.key==="eraser"?eraserOptions.open()
                              :modelData.key==="selection"?selectionOptions.open()
                              :win.chooseTool(modelData.key)
                    ToolTip.visible:hovered
                    ToolTip.text:modelData.label
                }
            }
            ToolButton{id:optionsButton;objectName:"drawingOptions";focusPolicy:Qt.NoFocus;width:38;height:42;onClicked:toolOptions.open();contentItem:Item{Rectangle{objectName:"colorIndicator";anchors.centerIn:parent;width:20;height:20;radius:10;color:win.inkColor;border.color:"#aeb8c8";border.width:1}}}
            ToolButton{objectName:"figureOptionsButton";width:36;height:42;text:"△";font.pixelSize:22;onClicked:figureOptions.open();ToolTip.visible:hovered;ToolTip.text:qsTr("Figures")}
            ToolButton{width:36;height:42;text:"+";font.pixelSize:22;onClicked:pageOptions.open();ToolTip.visible:hovered;ToolTip.text:qsTr("Add PDF page")}
            ToolButton{objectName:"commandMenu";focusPolicy:Qt.NoFocus;width:30;height:42;text:"⋮";font.pixelSize:22;onClicked:win.showCommands("")}
        }
    }
    Popup{
        id:toolOptions;objectName:"toolOptions";width:278;height:326
        x:Math.min(win.width-width-12,dock.x+dock.width-width);y:dock.y-height-10
        modal:false;focus:true;closePolicy:Popup.CloseOnEscape|Popup.CloseOnPressOutside
        background:Rectangle{color:"#f520252c";border.color:"#414955";radius:14}
        ColumnLayout{anchors.fill:parent;spacing:9
            RowLayout{Label{text:qsTr("Ink");Layout.fillWidth:true;color:"#b2bdca"}Label{text:win.penWidth.toFixed(1)+" pt";font.pixelSize:12}}
            RowLayout{spacing:10;Repeater{model:win.inkSwatches
                Rectangle{required property color modelData;objectName:"inkSwatch_"+modelData.toString();width:30;height:30;radius:15;color:modelData;border.width:2;border.color:win.inkColor===modelData?"white":"#606875";MouseArea{anchors.fill:parent;onClicked:win.applyInkColor(parent.modelData)}}
            }}
            Slider{Layout.fillWidth:true;from:.5;to:12;stepSize:.5;value:win.penWidth;onMoved:win.penWidth=value}
            RowLayout{ToolButton{text:qsTr("Eraser");onClicked:{win.chooseTool("eraser");toolOptions.close()}}ToolButton{text:qsTr("Undo");enabled:backend.canUndo;onClicked:win.executeCommand("undo")}ToolButton{text:qsTr("Redo");enabled:backend.canRedo;onClicked:win.executeCommand("redo")}}
            RowLayout{ToolButton{text:qsTr("Stroke eraser");onClicked:{win.chooseTool("eraser");toolOptions.close()}}ToolButton{text:qsTr("White eraser");onClicked:{win.chooseTool("whiteout");toolOptions.close()}}}
            CheckBox{text:qsTr("Stylus only");checked:win.stylusOnly;onToggled:win.stylusOnly=checked}
        }
        onClosed:win.restoreEditorFocus()
    }
    Label{anchors.left:parent.left;anchors.bottom:parent.bottom;anchors.margins:8;visible:backend.loaded;text:(backend.dirty?"● ":"")+(backend.page+1)+" / "+backend.pageCount+"   "+Math.round(win.zoom*100)+"%"+(win.message?" · "+win.message:"")+(win.keyPrefix?"  "+win.keyPrefix:"");font.pixelSize:11;color:"#8993a2"}
    Popup{
        id:commands;objectName:"commands";x:16;y:win.height-height-16;width:Math.min(720,win.width-32)
        height:Math.min(390,commandList.contentHeight+74);modal:false;focus:true
        closePolicy:Popup.CloseOnEscape|Popup.CloseOnPressOutside
        background:Rectangle{color:"#f51a1e25";radius:8;border.color:"#424b59"}
        ColumnLayout{anchors.fill:parent;spacing:4
            ListView{id:commandList;objectName:"commandList";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:win.filteredActions;currentIndex:0
                delegate:ItemDelegate{required property var modelData;required property int index;width:commandList.width;height:42;highlighted:commandList.currentIndex===index
                    contentItem:RowLayout{Label{text:modelData.name;font.family:"monospace";font.pixelSize:13;Layout.preferredWidth:220}Label{text:modelData.label;color:"#9ba8ba";font.pixelSize:12;Layout.fillWidth:true;elide:Text.ElideRight}Label{text:modelData.hint;font.pixelSize:10;color:"#737f91";Layout.maximumWidth:145;elide:Text.ElideRight}}
                    onClicked:{commandList.currentIndex=index;win.acceptCommand()}
                }
            }
            RowLayout{Label{text:":";font.pixelSize:22;color:theme.accent}TextField{id:commandInput;background:Rectangle{color:"transparent"} Material.containerStyle:Material.Filled;objectName:"commandInput";Layout.fillWidth:true;placeholderText:"";font.family:"monospace";font.pixelSize:15;selectByMouse:true
                onTextEdited:extra.beginRecall()
                onTextChanged:commandList.currentIndex=0
                Keys.onPressed:function(event){
                    if((event.key===Qt.Key_Down||event.key===Qt.Key_Up)&&!(event.modifiers&Qt.ControlModifier)){
                        text=extra.recallCommand(event.key===Qt.Key_Up?-1:1,text)
                        cursorPosition=text.length;event.accepted=true
                    }else if(event.key===Qt.Key_Down||event.key===Qt.Key_Up||((event.modifiers&Qt.ControlModifier)&&(event.key===Qt.Key_N||event.key===Qt.Key_P))){
                        const direction=(event.key===Qt.Key_Down||event.key===Qt.Key_N)?1:-1
                        commandList.currentIndex=Math.max(0,Math.min(commandList.count-1,commandList.currentIndex+direction))
                        commandList.positionViewAtIndex(commandList.currentIndex,ListView.Contain);event.accepted=true
                    }else if(event.key===Qt.Key_Tab){let a=win.filteredActions[commandList.currentIndex];if(a)text=a.name+" ";event.accepted=true}
                    else if(event.key===Qt.Key_Return||event.key===Qt.Key_Enter){win.acceptCommand();event.accepted=true}
                }
            }}
            Label{text:win.message||qsTr("↑ ↓ history · Ctrl+N/P select · Enter execute · Tab complete · Esc close");font.pixelSize:11;color:"#8e9aad"}
        }
        onClosed:win.restoreEditorFocus()
    }
    Popup {
        id:figureOptions;objectName:"figureOptions";width:270;height:196
        x:dock.x+dock.width-width;y:dock.y-height-10;focus:true
        background:Rectangle{color:"#f520252c";border.color:"#414955";radius:14}
        ColumnLayout {
            anchors.fill:parent
            Repeater {
                model:[{key:"rectangle",name:qsTr("Rectangle"),shortcut:"R"},
                       {key:"circle",name:qsTr("Circle"),shortcut:qsTr("Shift+I")},
                       {key:"arrow",name:qsTr("Arrow"),shortcut:"A"}]
                ToolButton {
                    required property var modelData
                    Layout.fillWidth:true
                    text:modelData.name+"  "+modelData.shortcut
                    onClicked:{win.chooseTool(modelData.key);figureOptions.close()}
                }
            }
            CheckBox{text:qsTr("Filled shapes");checked:win.figureFilled;onToggled:win.figureFilled=checked}
        }
        onClosed:reader.forceActiveFocus()
    }
    Popup {
        id:eraserOptions;objectName:"eraserOptions";width:250;height:108
        x:dock.x+(dock.width-width)/2;y:dock.y-height-10;focus:true
        background:Rectangle{color:"#f520252c";border.color:"#414955";radius:14}
        ColumnLayout {
            anchors.fill:parent
            Button{objectName:"strokeEraserChoice";Layout.fillWidth:true;flat:true;text:qsTr("Stroke eraser");onClicked:{eraserOptions.close();win.chooseTool("eraser")}}
            Button{objectName:"whiteEraserChoice";Layout.fillWidth:true;flat:true;text:qsTr("White eraser");onClicked:{eraserOptions.close();win.chooseTool("whiteout")}}
        }
        onClosed:reader.forceActiveFocus()
    }
    Popup {
        id:selectionOptions;objectName:"selectionOptions";width:350;height:108
        x:dock.x+(dock.width-width)/2;y:dock.y-height-10;focus:true
        background:Rectangle{color:"#f520252c";border.color:"#414955";radius:14}
        ColumnLayout {
            anchors.fill:parent
            Button{Layout.fillWidth:true;flat:true;text:qsTr("Lasso selection")+"  Ctrl+Alt+L";onClicked:{selectionOptions.close();win.chooseTool("lasso")}}
            Button{Layout.fillWidth:true;flat:true;text:qsTr("Rectangular selection")+"  Ctrl+Alt+R";onClicked:{selectionOptions.close();win.chooseTool("box_select")}}
        }
        onClosed:reader.forceActiveFocus()
    }
    Popup {
        id: selectionMenu
        objectName: "pdfSelectionMenu"
        parent: Overlay.overlay
        modal: false
        focus: true
        padding: 0
        background: null
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        readonly property string pdfMode: qsTr("PDF text highlight")
        readonly property string sioyekMode: qsTr("Sioyek highlight")
        readonly property var colorNames: [qsTr("Yellow"), qsTr("Blue"), qsTr("Red"),
                                           qsTr("Green"), qsTr("Purple"), qsTr("Orange")]
        readonly property int panelWidth: 246
        readonly property int menuPadding: 6
        readonly property int rowHeight: 34
        readonly property int flyoutWidth: 210
        property int panelX: 0
        property int panelY: 0
        property bool flyoutOnRight: true
        property string flyout: ""
        readonly property bool hasFlyout: flyout !== ""
        readonly property int panelHeight: 3 * rowHeight + 2 * menuPadding
        readonly property int flyoutHeight: (flyout === "mode" ? 2 : colorNames.length)
                                             * rowHeight + 2 * menuPadding
        readonly property int flyoutY: Math.min(panelY + menuPadding + rowHeight,
                                                parent.height - flyoutHeight)
        x: panelX - (hasFlyout && !flyoutOnRight ? flyoutWidth : 0)
        y: hasFlyout ? Math.min(panelY, flyoutY) : panelY
        width: panelWidth + (hasFlyout ? flyoutWidth : 0)
        height: hasFlyout ? Math.max(panelY + panelHeight, flyoutY + flyoutHeight) - y
                          : panelHeight

        function showAt(point) {
            panelX = Math.max(0, Math.min(point.x, parent.width - panelWidth))
            panelY = Math.max(0, Math.min(point.y, parent.height - panelHeight))
            flyoutOnRight = panelX + panelWidth + flyoutWidth <= parent.width
            open()
        }

        function hoverFlyout(name) {
            // The pointer may cross the other control on its way to the flyout.
            if (flyout === name) {
                hoverDelay.stop()
                return
            }
            hoverDelay.destination = name
            hoverDelay.restart()
        }

        function focusFlyout(name) {
            hoverDelay.stop()
            flyout = name
            flyoutEntries.itemAt(0).forceActiveFocus(Qt.TabFocusReason)
        }

        function applyHighlight(mode, color) {
            close()
            extra.applySelectionHighlight(mode, color)
        }

        onOpened: copySelection.forceActiveFocus()
        onClosed: {
            hoverDelay.stop()
            flyout = ""
            win.restoreEditorFocus()
        }

        Timer {
            id: hoverDelay
            interval: 180
            property string destination
            onTriggered: selectionMenu.flyout = destination
        }

        component SelectionPanel: Rectangle {
            color: "#f51a1e25"
            radius: 8
            border.color: "#424b59"
        }

        component SelectionAction: ItemDelegate {
            id: action
            property color swatch: "transparent"
            height: selectionMenu.rowHeight
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            padding: 8
            font.pixelSize: 13
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            background: Rectangle {
                radius: 4
                color: action.pressed ? "#465163"
                     : action.hovered || action.visualFocus ? "#343e4c" : "transparent"
            }
            contentItem: Row {
                spacing: 8
                Item {
                    visible: action.swatch.a > 0
                    width: action.text ? 14 : parent.width
                    height: parent.height
                    Rectangle {
                        anchors.centerIn: parent
                        width: 14
                        height: 14
                        radius: width / 2
                        color: action.swatch
                        border.color: "#606875"
                    }
                }
                Label {
                    visible: !!action.text
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - (action.swatch.a > 0 ? 22 : 0)
                    color: "#dce4ee"
                    text: action.text
                    font: action.font
                    elide: Text.ElideRight
                }
            }
        }

        contentItem: Item {
            HoverHandler {
                onHoveredChanged: if (!hovered) selectionMenu.hoverFlyout("")
            }

            SelectionPanel {
                x: selectionMenu.panelX - selectionMenu.x
                y: selectionMenu.panelY - selectionMenu.y
                width: selectionMenu.panelWidth
                height: selectionMenu.panelHeight

                Column {
                    anchors.fill: parent
                    anchors.margins: selectionMenu.menuPadding
                    SelectionAction {
                        id: copySelection
                        objectName: "copyPdfSelection"
                        width: parent.width
                        text: qsTr("Copy")
                        onHoveredChanged: if (hovered) selectionMenu.hoverFlyout("")
                        Keys.onDownPressed: repeatSelection.forceActiveFocus(Qt.TabFocusReason)
                        onClicked: {
                            selectionMenu.close()
                            backend.copySelection()
                        }
                    }
                    Row {
                        width: parent.width
                        SelectionAction {
                            id: repeatSelection
                            objectName: "repeatSelectionHighlight"
                            width: parent.width - colorSelection.width - divider.width
                            text: extra.selectionHighlightMode === "sioyek"
                                  ? selectionMenu.sioyekMode : selectionMenu.pdfMode
                            onHoveredChanged: if (hovered) selectionMenu.hoverFlyout("mode")
                            Keys.onRightPressed: selectionMenu.focusFlyout("mode")
                            Keys.onUpPressed: copySelection.forceActiveFocus(Qt.TabFocusReason)
                            Keys.onDownPressed: commentSelection.forceActiveFocus(Qt.TabFocusReason)
                            onClicked: selectionMenu.applyHighlight(extra.selectionHighlightMode,
                                                                    extra.selectionHighlightColor)
                        }
                        Rectangle {
                            id: divider
                            anchors.verticalCenter: parent.verticalCenter
                            width: 1
                            height: 22
                            color: "#424b59"
                        }
                        SelectionAction {
                            id: colorSelection
                            objectName: "selectionHighlightColorButton"
                            width: 42
                            swatch: extra.highlightColor(extra.selectionHighlightColor)
                            Accessible.name: qsTr("Highlight color") + " · " + selectionMenu.colorNames[
                                extra.selectionHighlightColor.charCodeAt(0) - 97]
                            onHoveredChanged: if (hovered) selectionMenu.hoverFlyout("color")
                            Keys.onRightPressed: selectionMenu.focusFlyout("color")
                            Keys.onUpPressed: copySelection.forceActiveFocus(Qt.TabFocusReason)
                            Keys.onDownPressed: commentSelection.forceActiveFocus(Qt.TabFocusReason)
                            onClicked: selectionMenu.focusFlyout("color")
                        }
                    }
                    SelectionAction {
                        id: commentSelection
                        objectName: "commentPdfSelection"
                        width: parent.width
                        text: qsTr("Comment")
                        onHoveredChanged: if (hovered) selectionMenu.hoverFlyout("")
                        Keys.onUpPressed: repeatSelection.forceActiveFocus(Qt.TabFocusReason)
                        onClicked: {
                            selectionMenu.close()
                            win.openSelectionComment()
                        }
                    }
                }
            }

            SelectionPanel {
                objectName: "selectionHighlightFlyout"
                visible: selectionMenu.hasFlyout
                x: selectionMenu.flyoutOnRight ? selectionMenu.panelWidth : 0
                y: selectionMenu.flyoutY - selectionMenu.y
                width: selectionMenu.flyoutWidth
                height: selectionMenu.flyoutHeight

                HoverHandler { onHoveredChanged: if (hovered) hoverDelay.stop() }
                Column {
                    anchors.fill: parent
                    anchors.margins: selectionMenu.menuPadding

                    Repeater {
                        id: flyoutEntries
                        model: selectionMenu.flyout === "mode"
                               ? [selectionMenu.pdfMode, selectionMenu.sioyekMode]
                               : selectionMenu.colorNames
                        SelectionAction {
                            required property int index
                            required property string modelData
                            readonly property bool isMode: selectionMenu.flyout === "mode"
                            readonly property string letter: String.fromCharCode(97 + index)
                            objectName: isMode
                                        ? (index === 0 ? "selectionPdfHighlight" : "selectionSioyekHighlight")
                                        : "selectionHighlightColor_" + letter
                            width: parent.width
                            text: modelData
                            swatch: isMode ? "transparent" : extra.highlightColor(letter)
                            Keys.onUpPressed: flyoutEntries.itemAt(Math.max(0, index - 1))
                                                           .forceActiveFocus(Qt.TabFocusReason)
                            Keys.onDownPressed: flyoutEntries.itemAt(Math.min(flyoutEntries.count - 1, index + 1))
                                                             .forceActiveFocus(Qt.TabFocusReason)
                            Keys.onLeftPressed: {
                                const opener = isMode ? repeatSelection : colorSelection
                                selectionMenu.flyout = ""
                                opener.forceActiveFocus(Qt.TabFocusReason)
                            }
                            onClicked: {
                                if (isMode)
                                    selectionMenu.applyHighlight(index === 0 ? "pdf" : "sioyek",
                                                                 extra.selectionHighlightColor)
                                else
                                    selectionMenu.applyHighlight(extra.selectionHighlightMode, letter)
                            }
                        }
                    }
                }
            }
        }
    }
    Popup {
        id: highlightOptions
        width: 278
        height: highlightChoices.implicitHeight + 24
        x: dock.x + (dock.width-width)/2
        y: dock.y-height-10
        focus: true
        background: Rectangle { color: "#f520252c"; border.color: "#414955"; radius: 14 }
        ColumnLayout {
            id: highlightChoices
            anchors.fill: parent
            Button {
                Layout.fillWidth: true; flat: true
                text: qsTr("Text highlighter (cursor)")
                onClicked: { highlightOptions.close(); win.chooseTool("text_highlight") }
            }
            Button {
                Layout.fillWidth: true; flat: true
                text: qsTr("Sioyek highlight · h + letter")
                onClicked: {
                    highlightOptions.close()
                    win.chooseTool("cursor")
                    if (backend.selectedText().trim())
                        win.showCommands("add_highlight ")
                    else
                        win.message = qsTr("Select text, then press h and a letter")
                }
            }
            Button {
                Layout.fillWidth: true; flat: true
                text: qsTr("Handwritten highlighter")
                onClicked: { highlightOptions.close(); win.chooseTool("highlight") }
            }
        }
        onClosed: if (!commands.opened) reader.forceActiveFocus()
    }
    Popup {
        id:pageOptions;objectName:"pageOptions";width:270;height:216;x:dock.x+dock.width-width;y:dock.y-height-10;focus:true
        background:Rectangle{color:"#f520252c";border.color:"#414955";radius:14}
        ColumnLayout{anchors.fill:parent
            Label{text:qsTr("Insert PDF page after this page");font.pixelSize:12}
            Repeater{model:[{key:"blank",name:qsTr("Blank · A4")},{key:"grid",name:qsTr("Grid · 5 mm · A4")},{key:"ruled",name:qsTr("Ruled · A4")}]
                Button{required property var modelData;Layout.fillWidth:true;flat:true;text:modelData.name;onClicked:{backend.addTemplate(modelData.key);pageOptions.close();win.goPage(backend.page)}}
            }
        }
        onClosed:reader.forceActiveFocus()
    }
    Connections {
        target:extra
        function onHelperVisibleChanged(){if(extra.helperVisible)referencePreview.open();else referencePreview.close()}
    }
    Popup {
        id:referencePreview
        objectName:"referencePreview"
        popupType:Popup.Item
        x:(win.width-width)/2
        y:(win.height-height)/2
        width:Math.min(win.width-64,940)
        height:Math.min(win.height-72,720)
        focus:true
        modal:false
        closePolicy:Popup.CloseOnEscape|Popup.CloseOnPressOutside
        padding:0
        background:Rectangle{color:"#14171c"}
        onClosed:{extra.helperVisible=false;win.dismissVisual();reader.forceActiveFocus()}
        ReferenceSurface {
            id:helperViewport
            scrollSpeed:win.scrollSpeed
            anchors.fill:parent
            document:win.documentBackend
            documentPath:extra.helperPath
            active:extra.helperVisible&&!extra.helperUpdating
            onCloseRequested:referencePreview.close()
            onViewMoved:function(page,y,scale){
                if(!extra.positioningHelper){extra.helperPage=page;extra.helperZoom=scale;extra.helperMoved(y)}
            }
        }
    }
    Popup{
        id:navigation;objectName:"navigation";x:16;y:win.height-height-16;width:Math.min(740,win.width-32);height:Math.min(470,navigationList.contentHeight+120);focus:true
        closePolicy:Popup.CloseOnEscape|Popup.CloseOnPressOutside
        background:Rectangle{color:"#f51a1e25";border.color:"#424b59";radius:8}
        ColumnLayout{anchors.fill:parent
            Label{text:win.navigationTitle;color:"#aeb9c8";font.pixelSize:12}
            ListView{id:navigationList;objectName:"navigationList";Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:win.filteredNavigation;currentIndex:0
                delegate: ItemDelegate {
                    id: navRow
                    required property var modelData
                    required property int index
                    width: navigationList.width
                    height: modelData.detail ? 58 : 44
                    highlighted: index === navigationList.currentIndex
                    contentItem: ColumnLayout {
                        spacing: 2
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: (navRow.modelData.page === undefined ? "" : (navRow.modelData.page+1) + "  ") +
                                  (navRow.modelData.text || navRow.modelData.path || "")
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: !!navRow.modelData.detail
                            text: navRow.modelData.detail || ""
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                            color: "#aeb9c8"
                        }
                    }
                    ToolTip.visible: hovered && !!modelData.text
                    ToolTip.text: modelData.text || ""
                    ToolTip.delay: 600
                    onClicked: { navigationList.currentIndex=index; win.activateNavigation() }
                }
            }
            TextField{id:navigationInput;objectName:"navigationInput";Layout.fillWidth:true;placeholderText:qsTr("Filter…");onTextChanged:navigationList.currentIndex=0
                Keys.onPressed:function(event){if(event.key===Qt.Key_Down){navigationList.currentIndex=Math.min(navigationList.count-1,navigationList.currentIndex+1);navigationList.positionViewAtIndex(navigationList.currentIndex,ListView.Contain);event.accepted=true}else if(event.key===Qt.Key_Up){navigationList.currentIndex=Math.max(0,navigationList.currentIndex-1);navigationList.positionViewAtIndex(navigationList.currentIndex,ListView.Contain);event.accepted=true}else if(event.key===Qt.Key_Return||event.key===Qt.Key_Enter){win.activateNavigation();event.accepted=true}else if(event.key===Qt.Key_Delete){let item=win.filteredNavigation[navigationList.currentIndex];if(item)extra.removeListItem(win.navigationKind,item);event.accepted=true}}
            }
            Label{visible:!navigationList.count;text:qsTr("No entries");color:"#8e9aad";font.pixelSize:12}
        }
        onClosed:reader.forceActiveFocus()
    }
    Dialog {
        id: highlightCommentDialog
        objectName: "highlightCommentDialog"
        property var annotation: ({})
        property string sourceText: ""
        property bool showingPreview: false
        property bool drafting: true
        anchors.centerIn: parent
        width: 460
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        title: qsTr("Highlight comment")
        onOpened: {
            drafting = !showingPreview
            if (showingPreview) commentMode.forceActiveFocus()
            else highlightCommentInput.forceActiveFocus()
        }
        onClosed: reader.forceActiveFocus()
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                text: highlightCommentDialog.sourceText
                visible: !!text
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 150
                visible: !highlightCommentDialog.showingPreview
                TextArea {
                    id: highlightCommentInput
                    objectName: "highlightCommentInput"
                    placeholderText: qsTr("Write a comment")
                    wrapMode: TextEdit.Wrap
                    textFormat: TextEdit.PlainText
                }
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 150
                visible: highlightCommentDialog.showingPreview
                clip: true
                contentWidth: availableWidth
                background: Rectangle { color: "#fff1ac"; border.color: "#d6b75c"; radius: 7 }
                Text {
                    objectName: "highlightCommentPreview"
                    width: parent.width
                    padding: 12
                    text: backend.noteHtml(highlightCommentInput.text)
                    textFormat: Text.RichText
                    wrapMode: Text.Wrap
                    font.family: "Nimbus Sans"
                    font.pixelSize: 15
                    color: "#302c1e"
                }
            }
        }
        footer: DialogButtonBox {
            Button {
                id: commentMode
                objectName: "highlightCommentMode"
                text: highlightCommentDialog.showingPreview ? qsTr("Edit") : qsTr("Preview")
                visible: !!highlightCommentInput.text.trim() || highlightCommentDialog.showingPreview
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                onClicked: {
                    highlightCommentDialog.showingPreview = !highlightCommentDialog.showingPreview
                    if (!highlightCommentDialog.showingPreview) {
                        highlightCommentDialog.drafting = true
                        highlightCommentInput.forceActiveFocus()
                    }
                }
            }
            Button {
                text: highlightCommentDialog.drafting ? qsTr("Cancel") : qsTr("Close")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: highlightCommentDialog.reject()
            }
            Button {
                objectName: "saveHighlightComment"
                text: qsTr("Save")
                visible: highlightCommentDialog.drafting
                enabled: !!highlightCommentDialog.annotation.id || !!highlightCommentInput.text.trim()
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: highlightCommentDialog.accept()
            }
        }
        onAccepted: {
            if (annotation.id) {
                backend.setHighlightComment(annotation.page, annotation.id, highlightCommentInput.text)
            } else {
                backend.commentSelection(extra.highlightColor(extra.selectionHighlightColor),
                                         highlightCommentInput.text)
                win.clearSelections()
            }
        }
    }
    Dialog {
        id: unsaved; anchors.centerIn: parent; modal: true; width: 410
        title: qsTr("Save your changes?")
        Label { text: qsTr("There are notes that have not been saved in the PDF."); width: parent.width; wrapMode: Text.WordWrap }
        footer: DialogButtonBox {
            Button { text: qsTr("Cancel"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole; onClicked: {win.pendingAction="";win.pendingForward=({});extra.pendingView=({});unsaved.close()} }
            Button { text: qsTr("Discard"); DialogButtonBox.buttonRole: DialogButtonBox.DestructiveRole; onClicked: {unsaved.close();win.finishAction()} }
            Button { text: qsTr("Save"); DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole; onClicked: {if(win.saveNow()) {unsaved.close();win.finishAction()}} }
        }
    }
    Dialog {
        id: failure; property string message: ""
        anchors.centerIn: parent; width: 460; title: qsTr("Could not complete the operation"); modal: true
        standardButtons: Dialog.Ok
        Label { width: parent.width; text: failure.message; wrapMode: Text.WordWrap }
    }

}
