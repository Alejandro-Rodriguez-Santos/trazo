import QtQuick
import QtQuick.Controls
import QtQuick.Window

QtObject {
    id: extra
    required property var host
    required property var backend
    property var data: ({})
    property var toc: []
    property var history: []
    property int historyIndex: -1
    property bool restoring: false
    property string lastPath: ""
    property var pendingView: ({})
    property var portalStart: ({})
    property int editingPortal: -1
    property bool visualScroll: false
    property bool rulerBox: false
    property var visualMark: ({})
    property var visualLines: []
    property int visualIndex: -1
    property bool syncTex: false
    property bool dark: false
    property bool customColor: false
    property bool presentation: false
    property bool scrollbars: false
    property bool horizontalLock: false
    property bool autoHighlight: false
    property string highlightType: "a"
    readonly property var selectionHighlightColors: ["#e7c844", "#3b82f6", "#ef4444",
                                                     "#14a674", "#aa60d9", "#f59e0b"]
    readonly property var selectionHighlightStyle: (data.settings || {}).selectionHighlight || ({})
    readonly property string selectionHighlightMode: selectionHighlightStyle.mode === "sioyek" ? "sioyek" : "pdf"
    readonly property string selectionHighlightColor: /^[a-f]$/.test(selectionHighlightStyle.color || "")
                                                      ? selectionHighlightStyle.color : "a"

    function applySelectionHighlight(mode, type) {
        if (!backend.selectedText().trim())
            return
        if (mode === "sioyek")
            highlight(type)
        else
            backend.highlightSelection(highlightColor(type))
        if (mode !== selectionHighlightMode || type !== selectionHighlightColor) {
            data.settings = data.settings || {}
            data.settings.selectionHighlight = {mode: mode, color: type}
            persist()
        }
    }
    function highlightColor(type) {
        const index = type.charCodeAt(0) - 97
        return index < selectionHighlightColors.length
            ? selectionHighlightColors[index]
            : Qt.hsla(index/26,.67,.58,1)
    }
    property string pendingKey: ""
    property int helperPage: 0
    property real helperY: 0
    property bool helperVisible: false
    property string helperTitle: ""
    property string helperPath: ""
    property bool helperUpdating: false
    property real helperZoom: 1
    property rect helperBounds: Qt.rect(0,0,1,1)
    property bool helperFollowsPortals: false
    property int lastPortal: -1
    property int helperPortalIndex: -1
    property bool positioningHelper: false
    property var bindings: data.bindings || ({})
    readonly property var actionDefinitions: [
        ["open_prev_doc","Recently opened files","O"], ["open_document_embedded","Browse PDFs","Ctrl+O"], ["open_document_embedded_from_current_path","Browse this folder","Ctrl+Shift+O"],
        ["new_window","New window","Ctrl+T"], ["goto_window","Switch window",""], ["goto_toc","Table of contents","Alt+T"],
        ["next_chapter","Next chapter","gc"], ["prev_chapter","Previous chapter","gC"], ["prev_state","Back in history","Backspace"], ["next_state","Forward in history","Shift+Backspace"],
        ["set_mark","Set a mark","m + letter"], ["goto_mark","Go to mark","` + letter"], ["add_bookmark","Add bookmark","b"], ["goto_bookmark","Document bookmarks","gb"], ["goto_bookmark_g","All bookmarks","gB"], ["delete_bookmark","Delete nearest bookmark","db"],
        ["add_highlight","Highlight selection by type","h + letter"], ["add_highlight_with_current_type","Highlight selection",""], ["set_select_highlight_type","Highlight color type",""], ["toggle_select_highlight","Highlight selected text automatically",""],
        ["goto_highlight","Document highlights","gh"], ["goto_highlight_g","All highlights","gH"], ["goto_next_highlight","Next highlight",""], ["goto_prev_highlight","Previous highlight",""], ["goto_next_highlight_of_type","Next highlight of this color",""], ["goto_prev_highlight_of_type","Previous highlight of this color",""], ["delete_highlight","Delete nearest highlight","dh"],
        ["portal","Create a portal: source / destination","Alt+P"], ["goto_portal","Go to nearest portal",""], ["delete_portal","Delete nearest portal","dp"], ["edit_portal","Edit portal destination","P"], ["toggle_window_configuration","Reference / portal window","F12"],
        ["overview_definition","Preview reference on marked line","l"], ["goto_definition","Jump to marked reference","Ctrl+]"], ["portal_to_definition","Portal to marked reference","]"], ["overview_next_item","Preview next search result",""], ["overview_prev_item","Preview previous search result",""],
        ["set_ruler_mode","Reading line style","0 line · 1 box"], ["visual_mark_under_cursor","Set reading line",""], ["move_visual_mark_down","Next reading line","j"], ["move_visual_mark_up","Previous reading line","k"], ["toggle_visual_scroll","Scroll reading line","F7"],
        ["chapter_search","Search current chapter","g/"], ["external_search","Search selected text on the web","ss / sd"], ["set_search_engine","Configure web search engine","key URL"],
        ["fit_to_page_width_smart","Fit text width, excluding margins","F10"], ["toggle_scrollbar","Show / hide scrollbars",""], ["toggle_horizontal_scroll_lock","Lock horizontal scrolling",""],
        ["toggle_dark_mode","Dark reading colors","F8"], ["toggle_custom_color","Custom reading colors",""], ["set_custom_colors","Set reading colors","foreground background"], ["toggle_presentation_mode","Presentation mode","F5"],
        ["rotate_clockwise","Rotate page clockwise","r"], ["rotate_counterclockwise","Rotate page counterclockwise","R in reader mode"], ["open_link","Open PDF link","f"],
        ["toggle_synctex","SyncTeX inverse search","F4"], ["set_inverse_search_command","Configure SyncTeX editor command","%1 file · %2 line"],
        ["export","Export reader data","JSON path"], ["import","Import reader data","JSON path"], ["execute","Run a command in a terminal","%1 PDF · %2 name · %3 selection"], ["define_command","Define a reusable command","name command"], ["execute_predefined_command","Run a reusable command","name"],
        ["bind","Bind a shortcut to a command","shortcut command"], ["copy_window_size_config","Save window dimensions",""], ["embed_annotations","Save annotations in the PDF","Ctrl+S"]
    ]
    Component.onCompleted: {
        data=JSON.parse(JSON.stringify(backend.readerData()))
        if(data.settings){rulerBox=data.settings.rulerBox||false;if(data.settings.scrollSpeed)host.scrollSpeed=data.settings.scrollSpeed;if(data.settings.width)host.width=data.settings.width;if(data.settings.height)host.height=data.settings.height}
        const textSize = toolStyle("text").size
        if (typeof textSize === "number" && textSize >= 2 && textSize <= 144)
            host.textSize = textSize
    }
    function persist(){data=JSON.parse(JSON.stringify(data));backend.setReaderData(data)}
    function settings(){data.settings=data.settings||{};data.settings.scrollSpeed=host.scrollSpeed;persist()}
    function toolStyle(tool) {
        return ((data.settings || {}).toolStyles || {})[tool] || {}
    }
    function saveToolStyle(tool, property, value) {
        const style = toolStyle(tool)
        if (style[property] === value) return
        data.settings = data.settings || {}
        data.settings.toolStyles = data.settings.toolStyles || {}
        style[property] = value
        data.settings.toolStyles[tool] = style
        persist()
    }
    function location(){let view=host.captureView();view.path=backend.path;return view}
    function savePosition() {
        if(!backend.path || backend.path!==lastPath)return
        const view=restoring ? Object.assign({},restoreTimer.view,{path:backend.path}) : location()
        data.positions=data.positions||{}
        data.positions[backend.path]=view
        persist()
    }
    function remember(){
        if(restoring||!backend.path)return
        savePosition()
        const view=location(),previous=history[historyIndex]
        if(previous&&previous.path===view.path&&previous.page===view.page&&Math.abs(previous.y-view.y)<.01&&Math.abs(previous.zoom-view.zoom)<.01)return
        history=history.slice(0,historyIndex+1).concat([view]);historyIndex=history.length-1
    }
    function viewChanged(){if(!restoring&&backend.path===lastPath)positionSave.restart()}
    property Timer positionSave:Timer {interval:350;onTriggered:extra.savePosition()}
    function restore(view){
        positionSave.stop()
        restoring=true
        restoreTimer.view=Object.assign({},view)
        restoreTimer.attempts=0
        host.setZoom(view.zoom||1)
        restoring=true
        positionSave.stop()
        host.goPage(view.page||0)
        restoreTimer.restart()
    }
    property Timer restoreTimer: Timer {
        interval:16;property var view:({});property int attempts:0
        onTriggered:{
            const ready=host.restoreScroll(view)
            ++attempts
            if((ready&&attempts>=2)||attempts>=8)extra.restoring=false
            else restart()
        }
    }
    property var recallEntries: []
    property int recallIndex: 0
    property string recallDraft: ""
    function beginRecall(){recallEntries=[];recallIndex=0;recallDraft=""}
    function recallCommand(direction,current){
        if(!recallEntries.length){
            recallDraft=current
            const search=current.match(/^(search|search_backwards|chapter_search) (.*)$/)
            let entries=data.commandHistory||[]
            if(search)entries=entries.filter(v=>/^(search|search_backwards|chapter_search) /.test(v)).map(v=>search[1]+" "+v.replace(/^[^ ]+ /,""))
            recallEntries=entries.filter(v=>v.startsWith(current))
            recallIndex=recallEntries.length
        }
        recallIndex=Math.max(0,Math.min(recallEntries.length,recallIndex+direction))
        return recallIndex===recallEntries.length ? recallDraft : recallEntries[recallIndex]
    }
    function recordCommand(command){
        if(!command.trim())return
        data.commandHistory=(data.commandHistory||[]).filter(v=>v!==command).concat([command]).slice(-200)
        persist();beginRecall()
    }
    function adjustPages(at,delta){
        const path=backend.path;if(!backend.loaded){helperVisible=false;visualMark=({});visualLines=[]}function update(view){if(!view||view.path!==path||view.page===undefined)return;if(delta>0&&view.page>=at)view.page+=delta;else if(delta<0&&view.page>at)view.page+=delta;else if(delta<0&&view.page===at)view.page=Math.max(0,at-1)}
        Object.keys(data.marks||{}).forEach(k=>update(data.marks[k]));(data.bookmarks||[]).forEach(update);(data.portals||[]).forEach(p=>{update(p.source);update(p.destination)});Object.keys(data.highlights||{}).forEach(k=>(data.highlights[k]||[]).forEach(update));Object.keys(data.positions||{}).forEach(k=>update(data.positions[k]));history.forEach(update);update(portalStart);update(pendingView);if(restoring)update(restoreTimer.view);if(helperPath===path){if(delta>0&&helperPage>=at)helperPage+=delta;else if(delta<0&&helperPage>=at)helperPage=Math.max(0,helperPage-1)}persist()
    }
    function cancelRestore(){restoreTimer.stop();restoring=false}
    function jump(view){if(view.page===undefined)return;if(view.path&&view.path!==backend.path){pendingView=view;host.requestAction("path",view.path)}else restore(view)}
    function traverse(direction){if(!history.length)return;if(direction<0&&historyIndex===history.length-1){let current=location();let last=history[historyIndex];if(last.path!==current.path||last.page!==current.page||Math.abs(last.y-current.y)>.01){history=history.concat([current]);historyIndex++}}let next=Math.max(0,Math.min(history.length-1,historyIndex+direction));if(next===historyIndex)return;historyIndex=next;jump(history[next])}
    function highlightLabel(item) {
        switch (item.highlightMode) {
        case "cursor": return qsTr("Text highlighter (cursor)")
        case "sioyek": return qsTr("Sioyek highlight") + " · " + item.highlightType
        case "handwritten": return qsTr("Handwritten highlighter")
        case "underline": return qsTr("Underline")
        default: return qsTr("Highlight")
        }
    }
    function syncHighlights() {
        if (!backend.path)
            return
        data.highlights = data.highlights || {}
        data.highlights[backend.path] = backend.highlightList().map(item =>
            Object.assign({}, item, {path:backend.path}))
        persist()
    }
    function listHighlight(item, global) {
        const label = highlightLabel(item)
        const file = global && item.path ? item.path.split("/").pop() : ""
        return Object.assign({}, item, {
            text: item.text || label,
            detail: item.text ? [label, file].filter(Boolean).join(" · ") : file
        })
    }
    function documentOpened(){if(!backend.path||backend.path===lastPath)return;lastPath=backend.path;visualMark=({});visualLines=[];visualIndex=-1;lastPortal=-1;toc=backend.tableOfContents();let recent=data.recent||[];recent=recent.filter(v=>v.path!==backend.path);recent.unshift({path:backend.path,text:backend.fileName,page:0});data.recent=recent.slice(0,60);persist();if(pendingView.path===backend.path){let view=pendingView;pendingView=({});restore(view)}else {const saved=backend.readingPosition(backend.path);if(saved.page!==undefined){restore(saved)}else{history=history.slice(0,historyIndex+1).concat([location()]);historyIndex=history.length-1}}}
    property Connections backendEvents: Connections {target:extra.backend;function onChanged(){Qt.callLater(extra.documentOpened)}function onLeavingDocument(){extra.savePosition();extra.positionSave.stop();extra.cancelRestore()}function onOpened(path){extra.lastPath="";extra.documentOpened()}function onPageStructureChanged(at,delta){extra.adjustPages(at,delta)}function onStructureChanged(){Qt.callLater(function(){extra.toc=backend.tableOfContents()})}}
    function list(title,entries,kind){host.showNavigation(title,entries,kind)}
    function activate(kind,item){
        if(kind==="files"){if(item.directory){list(qsTr("Browse PDFs"),backend.listDirectory(item.path),"files");return false}host.requestAction("path",item.path)}
        else if(kind==="search")host.showMatch(item.index)
        else if(kind==="windows")backend.activateWindow(item.address)
        else if(kind==="links"){if(item.page!==undefined){remember();jump(Object.assign({path:backend.path,zoom:host.zoom},item))}else if(item.uri)Qt.openUrlExternally(item.uri)}
        else {remember();jump(kind==="highlights" ? Object.assign({zoom:host.zoom},item) : item)}return true
    }
    function removeListItem(kind,item){
        if(kind==="recent"){data.recent=(data.recent||[]).filter(v=>v.path!==item.path);persist();list(qsTr("Recently opened files"),data.recent,"recent")}
        else if(kind==="bookmarks"){data.bookmarks=(data.bookmarks||[]).filter(v=>v.id!==item.id);persist();execute("goto_bookmark","")}
        else if(kind==="highlights"){if(item.path&&item.path!==backend.path){host.message=qsTr("Open that PDF before deleting its highlight");return}backend.deleteAnnotation(item.page,item.id);syncHighlights();execute("goto_highlight","")}
    }
    function markKey(name){return name===name.toUpperCase()?"global:"+name:backend.path+":"+name}
    function nearest(items){if(!items.length)return -1;let current=location(),best=0,distance=Infinity;items.forEach((v,i)=>{let view=v.source||v;let delta=Math.abs((view.page||0)-current.page)*10000+Math.abs((view.y||0)-current.y);if((!view.path||view.path===backend.path)&&delta<distance){best=i;distance=delta}});return distance===Infinity?-1:best}
    function nearestPortal(){return nearest((data.portals||[]).filter(v=>v.source.path===backend.path))}
    function localPortals(){return (data.portals||[]).filter(v=>v.source.path===backend.path)}
    function showOverview(view,title,portalIndex) {
        if (view.page===undefined) {host.message=qsTr("No reference destination found");return}
        helperUpdating=true
        positioningHelper=true
        helperPortalIndex=portalIndex===undefined?-1:portalIndex
        helperPage=view.page
        helperPath=view.path||backend.path
        helperY=view.y||0
        helperTitle=title||qsTr("Reference")
        helperZoom=1
        helperBounds=helperPath===backend.path ? backend.previewBounds(helperPage,helperY) : Qt.rect(0,0,1,1)
        helperUpdating=false
        helperVisible=true
        host.refreshHelper()
    }
    function followPortals(){if(!helperVisible||!helperFollowsPortals)return;let local=localPortals(),index=nearest(local);if(index<0||lastPortal===index)return;lastPortal=index;helperPortalIndex=(data.portals||[]).findIndex(v=>JSON.stringify(v.source)===JSON.stringify(local[index].source));let view=local[index].destination;showOverview(view,qsTr("Portal"),helperPortalIndex)}
    function helperMoved(y){if(positioningHelper||helperPortalIndex<0||!helperVisible)return;let portals=data.portals||[];if(helperPortalIndex>=portals.length)return;portals[helperPortalIndex].destination=Object.assign({},portals[helperPortalIndex].destination,{page:helperPage,y:y,zoom:helperZoom});portalSave.restart()}
    property Timer portalSave:Timer{interval:350;onTriggered:extra.persist()}
    function setVisual(page,point){visualLines=backend.pageLines(page);if(!visualLines.length)return;let nearest=0,d=Infinity;visualLines.forEach((line,i)=>{let r=line.rect;let distance=Math.abs(r.y+r.height/2-point.y);if(distance<d){d=distance;nearest=i}});visualIndex=nearest;visualMark=visualLines[nearest]}
    function moveVisual(direction){if(!visualLines.length){setVisual(backend.page,Qt.point(.2,location().y));return}let next=visualIndex+direction;if(next<0||next>=visualLines.length){let page=visualMark.page+(direction>0?1:-1);if(page<0||page>=backend.pageCount)return;host.goPage(page);visualLines=backend.pageLines(page);if(!visualLines.length)return;next=direction>0?0:visualLines.length-1}visualIndex=next;visualMark=visualLines[next];host.ensureVisible(visualMark.page,visualMark.rect.y)}
    function reference(page,point,overview){
        if(pendingKey==="goto"&&visualMark.page!==undefined){pendingKey="";remember();jump({path:backend.path,page:visualMark.page,y:visualMark.rect.y,zoom:host.zoom});return}
        if(syncTex){backend.openSyncTexSource(page,point);return}
        host.dismissVisual();helperFollowsPortals=false;let hit=backend.resolveReference(page,point);if(hit.page!==undefined&&portalStart.page!==undefined){data.portals=data.portals||[];data.portals.push({source:portalStart,destination:Object.assign({path:backend.path,zoom:host.zoom},hit)});portalStart=({});persist();host.message=qsTr("Portal saved");return}if(hit.page!==undefined){if(overview)showOverview(hit,hit.heuristic?qsTr("Reference · inferred match"):qsTr("Reference"));else{remember();jump(Object.assign({path:backend.path,zoom:host.zoom},hit))}}else if(hit.uri)Qt.openUrlExternally(hit.uri)
    }
    function search(query,chapter,direction){let first=0,last=backend.pageCount-1;let range=query.match(/^<(\d+),(\d+)>(.*)$/);if(range){first=Number(range[1])-1;last=Number(range[2])-1;query=range[3]}else if(chapter&&toc.length){let entry=0;toc.forEach((v,i)=>{if(v.page<=backend.page)entry=i});first=toc[entry].page;let next=toc.slice(entry+1).find(v=>v.page>first&&v.depth<=toc[entry].depth);last=next?next.page-1:last}host.startSearch(query,first,last,direction||1)}
    function highlight(type) {
        if (!backend.selectedText().trim()) {
            host.message = qsTr("Select text first")
            return
        }
        if (type && /^[a-z]$/.test(type))
            highlightType = type
        backend.highlightSelection(highlightColor(highlightType), highlightType)
    }
    function handleKey(t,key,modifiers){
        if(pendingKey){let pending=pendingKey;pendingKey="";if(pending==="goto"&&t==="`"&&visualMark.page!==undefined){remember();jump({path:backend.path,page:visualMark.page,y:visualMark.rect.y,zoom:host.zoom});return true}if(/^[a-zA-Z]$/.test(t)){execute(pending==="mark"?"set_mark":pending==="goto"?"goto_mark":"add_highlight",t);return true}}
        const prefix=host.keyPrefix
        if(prefix==="g"&&({b:1,B:1,h:1,H:1,c:1,C:1})[t]){host.keyPrefix="";execute(({b:"goto_bookmark",B:"goto_bookmark_g",h:"goto_highlight",H:"goto_highlight_g",c:"next_chapter",C:"prev_chapter"})[t],"");return true}
        if(prefix==="d"&&({b:1,h:1,p:1})[t]){host.keyPrefix="";execute(({b:"delete_bookmark",h:"delete_highlight",p:"delete_portal"})[t],"");return true}
        if(prefix==="g"&&t==="/"){host.keyPrefix="";host.showCommands("chapter_search ");return true}
        if(prefix==="s"&&/^[a-z]$/.test(t)){host.keyPrefix="";execute("external_search",t);return true}
        if(prefix==="h"&&/^[a-z]$/.test(t)){host.keyPrefix="";highlight(t);return true}
        if(t==="m"){pendingKey="mark";host.message=qsTr("Mark name: a–z or A–Z");return true}
        if(t==="`"){pendingKey="goto";host.message=qsTr("Go to mark: a–z or A–Z");return true}
        if(t==="d"||t==="s"){host.keyPrefix=t;return true}
        if(t==="h"&&backend.selectedText()){host.keyPrefix="h";return true}
        if(t==="b"){host.showCommands("add_bookmark ");return true}
        if(t==="o"){host.requestAction("open","");return true}
        if(t==="O"){execute("open_prev_doc","");return true}
        if(t==="P"){execute("edit_portal","");return true}
        if(t==="f"){execute("open_link","");return true}
        if(t==="r"){execute("rotate_clockwise","");return true}
        if(t==="R"&&(host.tool==="cursor"||host.tool==="hand")){execute("rotate_counterclockwise","");return true}
        if(t==="]"){execute((modifiers&Qt.ControlModifier)?"goto_definition":"portal_to_definition","");return true}
        if((t==="j"||t==="k")&&visualMark.page!==undefined){moveVisual(t==="j"?1:-1);return true}
        if(t==="l"&&visualMark.page!==undefined){execute("overview_definition","");return true}
        if(key===Qt.Key_Home){host.showCommands("goto_page ");return true}
        if(key===Qt.Key_Backspace){execute((modifiers&Qt.ShiftModifier)?"next_state":"prev_state","");return true}
        const fkeys={};fkeys[Qt.Key_F4]="toggle_synctex";fkeys[Qt.Key_F5]="toggle_presentation_mode";fkeys[Qt.Key_F7]="toggle_visual_scroll";fkeys[Qt.Key_F8]="toggle_dark_mode";fkeys[Qt.Key_F10]="fit_to_page_width_smart";fkeys[Qt.Key_F12]="toggle_window_configuration";if(fkeys[key]){execute(fkeys[key],"");return true}return false
    }
    function execute(name,arg){
        let entries,index,view,local,rect
        switch(name){
        case "goto_page_with_page_number":host.showCommands("goto_page ");break
        case "open_prev_doc":list(qsTr("Recently opened files"),data.recent||[],"recent");break
        case "open_document_embedded":list(qsTr("Browse PDFs"),backend.listDirectory(arg),"files");break
        case "open_document_embedded_from_current_path":list(qsTr("Browse this folder"),backend.listDirectory(backend.path.substring(0,backend.path.lastIndexOf('/'))),"files");break
        case "new_window":backend.newWindow();break
        case "goto_window":list(qsTr("Switch window"),backend.windowList(),"windows");break
        case "goto_toc":list(qsTr("Table of contents"),toc,"locations");break
        case "next_chapter":case "prev_chapter":view=location();entries=toc.filter(v=>name==="next_chapter"?(v.page>view.page||v.page===view.page&&v.y>view.y+.015):(v.page<view.page||v.page===view.page&&v.y<view.y-.015));if(entries.length){remember();jump(Object.assign({path:backend.path,zoom:host.zoom},name==="next_chapter"?entries[0]:entries[entries.length-1]))}break
        case "prev_state":case "next_state":if(editingPortal>=0&&name==="prev_state"&&editingPortal<data.portals.length){data.portals[editingPortal].destination=location();editingPortal=-1;persist()}traverse(name==="prev_state"?-1:1);break
        case "set_mark":if(!/^[a-zA-Z]$/.test(arg)){host.message=qsTr("Enter one letter");return false}data.marks=data.marks||{};data.marks[markKey(arg)]=location();persist();break
        case "goto_mark":view=(data.marks||{})[markKey(arg)];if(view){remember();jump(view)}else host.message=qsTr("Mark not found");break
        case "add_bookmark": {
            const selected = backend.selectedText().trim().replace(/\s+/g, " ")
            if (!arg && !selected) {
                host.message = qsTr("Enter a bookmark description")
                return false
            }
            data.bookmarks = data.bookmarks || []
            data.bookmarks.push(Object.assign(location(), {
                id: Date.now().toString(), text: arg || selected, excerpt: arg ? selected : ""
            }))
            persist()
            break
        }
        case "goto_bookmark":case "goto_bookmark_g":
            entries = (data.bookmarks || []).filter(v => name==="goto_bookmark_g" || v.path===backend.path)
            entries = entries.map(v => Object.assign({}, v, {
                detail: [v.excerpt, name==="goto_bookmark_g" && v.path ? v.path.split("/").pop() : ""]
                    .filter(Boolean).join(" · ")
            }))
            list(qsTr("Bookmarks"), entries, "bookmarks")
            break
        case "delete_bookmark":entries=(data.bookmarks||[]).filter(v=>v.path===backend.path);index=nearest(entries);if(index>=0){data.bookmarks=data.bookmarks.filter(v=>v.id!==entries[index].id);persist()}break
        case "add_highlight":case "add_highlight_with_current_type":highlight(arg);break
        case "set_select_highlight_type":if(!/^[a-z]$/.test(arg)){host.message=qsTr("Highlight type: a–z");return false}highlightType=arg;break
        case "toggle_select_highlight":autoHighlight=!autoHighlight;break
        case "goto_highlight":case "goto_highlight_g":syncHighlights();entries=[];Object.keys(data.highlights||{}).forEach(path=>{if(name==="goto_highlight_g"||path===backend.path)entries=entries.concat(data.highlights[path])});list(qsTr("Highlights"),entries.map(item=>listHighlight(item,name==="goto_highlight_g")),"highlights");break
        case "goto_next_highlight":case "goto_prev_highlight":case "goto_next_highlight_of_type":case "goto_prev_highlight_of_type":entries=backend.highlightList().filter(v=>name.indexOf("of_type")<0||(v.highlightMode==="sioyek"&&v.highlightType===highlightType)).sort((a,b)=>a.page-b.page||a.y-b.y);view=location();entries=entries.filter(v=>name.indexOf("next")>=0?(v.page>view.page||v.page===view.page&&v.y>view.y+.005):(v.page<view.page||v.page===view.page&&v.y<view.y-.005));if(entries.length){remember();jump(Object.assign({path:backend.path,zoom:host.zoom},name.indexOf("next")>=0?entries[0]:entries[entries.length-1]))}break
        case "delete_highlight":if(host.selectedAnnotation.id&&host.selectedAnnotation.highlightMode){backend.deleteAnnotation(host.selectedAnnotation.page,host.selectedAnnotation.id);host.selectedAnnotation=({});syncHighlights();break}entries=backend.highlightList();index=nearest(entries);if(index>=0){backend.deleteAnnotation(entries[index].page,entries[index].id);syncHighlights()}break
        case "portal":if(portalStart.page===undefined){portalStart=location();host.message=qsTr("Portal source set. Navigate to its destination and press Alt+P.")}else{data.portals=data.portals||[];data.portals.push({source:portalStart,destination:location()});portalStart=({});persist();host.message=qsTr("Portal saved")}break
        case "goto_portal":local=localPortals();index=nearest(local);if(index>=0){remember();jump(local[index].destination)}break
        case "delete_portal":local=localPortals();index=nearest(local);if(index>=0){let source=JSON.stringify(local[index].source);data.portals=data.portals.filter(v=>JSON.stringify(v.source)!==source);persist();lastPortal=-1}break
        case "edit_portal":local=localPortals();index=nearest(local);if(index>=0){editingPortal=data.portals.indexOf(local[index]);remember();jump(local[index].destination)}break
        case "toggle_window_configuration":helperFollowsPortals=true;helperVisible=!helperVisible;if(helperVisible){lastPortal=-1;followPortals();if(lastPortal<0)showOverview({page:backend.page,y:location().y},qsTr("Reference"))}break
        case "overview_definition":case "goto_definition":case "portal_to_definition":if(visualMark.page===undefined){host.message=qsTr("Right click a reference first");break}rect=visualMark.rect;view=backend.resolveReference(visualMark.page,Qt.point(rect.x+rect.width/2,rect.y+rect.height/2));if(view.page===undefined){host.message=qsTr("No reference destination found");break}if(name==="overview_definition")showOverview(view,qsTr("Reference"));else if(name==="goto_definition"){remember();jump(Object.assign({path:backend.path,zoom:host.zoom},view))}else{data.portals=data.portals||[];data.portals.push({source:location(),destination:Object.assign({path:backend.path,zoom:host.zoom},view)});persist()}break
        case "overview_next_item":case "overview_prev_item":if(host.matches.length){host.matchIndex=(host.matchIndex+(name==="overview_next_item"?1:-1)+host.matches.length)%host.matches.length;showOverview(host.matches[host.matchIndex],qsTr("Search result"))}break
        case "set_ruler_mode":rulerBox=arg==="1";data.settings=data.settings||{};data.settings.rulerBox=rulerBox;persist();break
        case "visual_mark_under_cursor":setVisual(backend.page,Qt.point(.2,location().y+.1));break
        case "move_visual_mark_down":moveVisual(1);break
        case "move_visual_mark_up":moveVisual(-1);break
        case "toggle_visual_scroll":visualScroll=!visualScroll;if(visualMark.page===undefined)setVisual(backend.page,Qt.point(.2,location().y));break
        case "chapter_search":if(!arg){host.showCommands("chapter_search ");return false}search(arg,true);break
        case "external_search":view=(data.searchEngines||{})[arg||"s"]||((arg||"s")==="d"?"https://duckduckgo.com/?q=":(arg||"s")==="g"?"https://www.google.com/search?q=":(arg||"s")==="s"?"https://scholar.google.com/scholar?q=":"");if(!view){host.message=qsTr("Configure that engine with set_search_engine");return false}if(!backend.selectedText()){host.message=qsTr("Select text first");break}Qt.openUrlExternally(view+encodeURIComponent(backend.selectedText()));break
        case "set_search_engine":entries=arg.split(/\s+/);if(entries.length<2||!/^https?:\/\//.test(entries[1])){host.message=qsTr("Use: letter https://search-url?q=");return false}data.searchEngines=data.searchEngines||{};data.searchEngines[entries[0]]=entries.slice(1).join(" ");persist();break
        case "fit_to_page_width_smart":rect=backend.contentBounds(backend.page);host.setZoom(1/rect.width);Qt.callLater(function(){host.smartScroll(rect)});break
        case "toggle_scrollbar":scrollbars=!scrollbars;break
        case "toggle_horizontal_scroll_lock":horizontalLock=!horizontalLock;break
        case "toggle_dark_mode":dark=!dark;backend.setViewColors(dark);break
        case "toggle_custom_color":customColor=!customColor;view=(data.settings||{});backend.setViewColors(dark,customColor?(view.foreground||"#d8dee9"):"",customColor?(view.background||"#20252d"):"");break
        case "set_custom_colors":entries=arg.split(/\s+/);if(entries.length!==2||!/^#[a-f0-9]{6}$/i.test(entries[0])||!/^#[a-f0-9]{6}$/i.test(entries[1])){host.message=qsTr("Use two #RRGGBB colors");return false}data.settings=data.settings||{};data.settings.foreground=entries[0];data.settings.background=entries[1];persist();break
        case "toggle_presentation_mode":presentation=!presentation;if(presentation){host.executeCommand("fit_to_page_height");host.showFullScreen();host.tool="hand"}else{host.setZoom(1);host.showNormal()}break
        case "rotate_clockwise":backend.rotatePage(90);break
        case "rotate_counterclockwise":backend.rotatePage(-90);break
        case "open_link":list(qsTr("PDF links"),backend.pageLinks(backend.page),"links");break
        case "toggle_synctex":syncTex=!syncTex;host.message=syncTex?qsTr("SyncTeX: right click to open source"):qsTr("SyncTeX off");break
        case "set_inverse_search_command":data.inverseSearchCommand=arg;persist();break
        case "export":if(!arg){host.message=qsTr("Enter the JSON destination path");return false}backend.exportReader(arg);break
        case "import":if(!arg){host.message=qsTr("Enter the JSON source path");return false}if(backend.importReader(arg))data=JSON.parse(JSON.stringify(backend.readerData()));break
        case "execute":if(!arg){host.message=qsTr("Enter a terminal command");return false}backend.executeInTerminal(arg);break
        case "define_command":entries=arg.split(/\s+/);if(entries.length<2)return false;if(host.actions.some(a=>a.name===entries[0])&&!(data.commands||{})[entries[0]]){host.message=qsTr("That command name is reserved");return false}data.commands=data.commands||{};data.commands[entries.shift()]=entries.join(" ");persist();break
        case "execute_predefined_command":if((data.commands||{})[arg])backend.executeInTerminal(data.commands[arg]);else host.message=qsTr("Command not defined");break
        case "bind":entries=arg.split(/\s+/);if(entries.length<2)return false;data.bindings=data.bindings||{};data.bindings[entries.shift()]=entries.join(" ");persist();break
        case "copy_window_size_config":data.settings=data.settings||{};data.settings.width=host.width;data.settings.height=host.height;persist();break
        case "embed_annotations":backend.embedBookmarks((data.bookmarks||[]).filter(v=>v.path===backend.path));host.saveNow();break
        default:if((data.commands||{})[name]){backend.executeInTerminal(data.commands[name]);return true}return null
        }return true
    }
}
