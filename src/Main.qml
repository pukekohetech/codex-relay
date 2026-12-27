import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 800
    height: 760
    minimumWidth: 740
    minimumHeight: 660
    visible: true
    title: monitorOnly ? "Relay · Live tickets" : "Codex Relay Team"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    Settings {
        id: prefs
        category: "Relay"
        property bool handover:true
        property bool trustPwd:false
        property bool trustLs:false
        property string roster: "{}"
    }
    property bool loaded:false
    function loadRun(folder,goal) {
        loaded=true
        path.text=folder
        prompt.text=goal
    }
    readonly property bool monitorOnly: !loaded && backend.state==="idle" && backend.boardId.length>0
    readonly property int finishedCount: backend.tickets.filter(t=>t.state==="done").length
    readonly property var activeRow: backend.tickets.find(t=>t.name===backend.current)
    readonly property string terminalHint: {
        if (activeRow?.state==="done")
            return win.monitorOnly || !prefs.handover ? qsTr("%1 complete. Exit the agent to continue.").arg(activeRow.action) : qsTr("%1 complete. Waiting for tools to finish before automatic handover.").arg(activeRow.action)
        if (activeRow?.state==="blocked")
            return qsTr("Ticket blocked. Check the review terminal for the question.")
        return qsTr("Agent running in Relay review. Check the terminal for approval requests.")
    }
    property int permissionMode: 0
    function launchTeam() {
        const policy={handover:prefs.handover,mode:["interactive","trusted","fallback"][permissionMode],pwd:prefs.trustPwd,ls:prefs.trustLs}
        return JSON.stringify(Object.assign({},team,{_policy:policy}))
    }
    Dialog {
        id: permissions
        anchors.centerIn:parent
        width:Math.min(win.width-40,550)
        modal:true
        title:qsTr("Antigravity permissions")
        background:Rectangle {color:theme.background; border.color:theme.accent; radius:theme.radius}
        standardButtons:Dialog.Close
        contentItem:ColumnLayout {
            spacing:6
            CheckBox {text:qsTr("Automatic handover after 8 seconds"); checked:prefs.handover; onClicked:prefs.handover=checked}
            Label { Layout.fillWidth:true; wrapMode:Text.Wrap; text:qsTr("Close the review session after its ticket moves to Done and its tools exit. Turn off to exit sessions manually.") }
            RadioButton {text:qsTr("Interactive"); checked:win.permissionMode===0; onClicked:win.permissionMode=0}
            Label {Layout.fillWidth:true; wrapMode:Text.Wrap; text:qsTr("Review commands in a terminal for each Antigravity ticket.")}
            RadioButton {text:qsTr("Trusted commands"); checked:win.permissionMode===1; onClicked:win.permissionMode=1}
            Label {Layout.fillWidth:true; wrapMode:Text.Wrap; text:qsTr("Run unattended. Relay remembers these choices and passes them to Antigravity only in this mode. If a command needs approval, Relay opens a fresh interactive attempt once.")}
            RowLayout {
                enabled:win.permissionMode===1
                CheckBox {text:qsTr("pwd · Show path"); checked:prefs.trustPwd; onClicked:prefs.trustPwd=checked}
                CheckBox {text:qsTr("ls · List files"); checked:prefs.trustLs; onClicked:prefs.trustLs=checked}
            }
            RadioButton {text:qsTr("Automatic Codex fallback"); checked:win.permissionMode===2; onClicked:win.permissionMode=2}
            Label {Layout.fillWidth:true; wrapMode:Text.Wrap; text:qsTr("For the next run, allow Codex to read and edit this project if Antigravity cannot prompt. One automatic retry per affected ticket.")}
        }
    }
    property var team: JSON.parse(prefs.roster)
    readonly property var roles: ["Planner","Researcher","Builder","Reviewer","Verifier"]
    function updateRole(role,agent,level,model) {
        let next=Object.assign({},team)
        next[role]={agent:agent, level:level, model:model}
        prefs.roster=JSON.stringify(next)
    }
    Dialog {
        id: editor
        objectName:"teamDialog"
        anchors.centerIn: parent
        width: Math.min(win.width-28,740)
        modal:true
        background:Rectangle { color:theme.background; radius:theme.radius; border.color:theme.accent }
        title:qsTr("Agent team")
        standardButtons:Dialog.Close
        contentItem: ColumnLayout {
            spacing:6
            Label { text:qsTr("Role                    Agent                         Reasoning                 Model ID (optional)"); opacity:0.8 }
            Repeater {
                model:win.roles
                RowLayout {
                    required property string modelData
                    readonly property string key:modelData.toLowerCase()
                    readonly property var config:win.team[key] || {agent:"Codex",level:"Default",model:""}
                    Layout.fillWidth:true
                    Label { text:modelData; Layout.preferredWidth:92 }
                    ComboBox {
                        Layout.preferredWidth:158
                        model:["Codex","Antigravity","Claude","Grok","Pi"]
                        currentIndex:model.indexOf(parent.config.agent)
                        onActivated:win.updateRole(parent.key,currentText,"Default","")
                    }
                    ComboBox {
                        Layout.preferredWidth:128
                        model: {
                            const common=["Default","low","medium","high"]
                            switch(parent.config.agent){
                                case "Antigravity":return common.concat(["xhigh","max","none"])
                                case "Claude":return common.concat(["xhigh","max"])
                                case "Pi":return common.concat(["xhigh","max","minimal","off"])
                                case "Grok":return common
                                default:return common.concat(["xhigh"])
                            }
                        }
                        currentIndex:model.indexOf(parent.config.level)
                        onActivated:win.updateRole(parent.key,parent.config.agent,currentText,parent.config.model)
                    }
                    TextField {
                        Layout.fillWidth:true
                        placeholderText:qsTr("Provider default")
                        text:parent.config.model
                        onTextEdited:win.updateRole(parent.key,parent.config.agent,parent.config.level,text)
                    }
                }
            }
            Label {
                Layout.fillWidth:true
                wrapMode:Text.Wrap
                text:qsTr("Changes save automatically. Each selected provider can read project files and edit the folder. Sign in to its CLI first. Available reasoning levels depend on the model.")
            }
            Button {
                text:qsTr("Reset to Codex")
                onClicked:prefs.roster="{}"
            }
        }
    }
    Shortcut { sequence:"Ctrl+P"; enabled:!backend.busy; onActivated:permissions.open() }
    Shortcut { sequence:"Ctrl+T"; enabled:!backend.busy; onActivated:editor.open() }
    readonly property bool pending: backend.state==="approval" || backend.state.startsWith("pending:")
    Dialog {
        id:fallback
        width:440
        anchors.centerIn:parent
        title:qsTr("Retry this ticket with Codex?")
        modal:true
        background:Rectangle { color:theme.background; border.color:theme.accent }
        standardButtons:Dialog.Ok | Dialog.Cancel
        contentItem:Label {
            text:qsTr("Codex can read and edit this project. Later tickets keep their assigned agents.")
            wrapMode:Text.Wrap
        }
        onAccepted:backend.respond("codex")
    }
    onClosing: event => { if (backend.busy) { event.accepted=false; log.append("Stop the relay before closing.") } }
    Connections {
        target: backend
        function onSelected(folder) { path.text=folder }
        function onOutput(text) {
            text=text.replace(/warn: wayland[^\n]*xdg-toplevel-icon[^\n]*/g,"Window icon unavailable. This does not affect the run.")
            log.text=(log.text+text).slice(-16000)
            log.cursorPosition=log.length
        }
    }
    Shortcut { sequence:"Ctrl+Return"; enabled:go.enabled; onActivated:go.clicked() }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 26
        spacing: 10
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        RowLayout {
            visible:!win.monitorOnly
            Label { text:"Codex Relay"; font.pixelSize:26; font.bold:true; Layout.fillWidth:true }
            Button { text:qsTr("Permissions"); enabled:!backend.busy; onClicked:permissions.open() }
            Button { text:qsTr("Agent team"); enabled:!backend.busy; onClicked:editor.open() }
            Label { text:qsTr("Max agents") }
            SpinBox { id:limit; from:1; to:100; value:5; editable:true; enabled:!backend.busy }
        }
        Label {visible:win.monitorOnly; text:qsTr("Live tickets"); font.pixelSize:26; font.bold:true}
        Label {visible:win.monitorOnly; text:qsTr("The original Relay window controls this run. This view follows the ticket files."); opacity:0.8}
        Label { visible:!win.monitorOnly; Layout.fillWidth:true; wrapMode:Text.Wrap; text:win.roles.map(r=>r+" · "+(win.team[r.toLowerCase()]?.agent || "Codex")).join("   "); opacity:0.8 }
        RowLayout {
            visible:!win.monitorOnly
            TextField { id:path; Layout.fillWidth:true; placeholderText:qsTr("Project folder"); enabled:!backend.busy }
            Button { text:qsTr("Browse…"); enabled:!backend.busy; onClicked:backend.browse() }
        }
        Label { visible:!win.monitorOnly; text:qsTr("Prompt"); font.bold:true }
        ScrollView {
            visible:!win.monitorOnly
            Layout.fillWidth:true
            Layout.fillHeight:true
            Layout.minimumHeight:64
            TextArea { id:prompt; placeholderText:qsTr("What should the agents do?"); wrapMode:TextEdit.Wrap; readOnly:backend.busy; selectByMouse:true }
        }
        RowLayout {
            visible:!win.monitorOnly
            Label { Layout.fillWidth:true; wrapMode:Text.Wrap; text:win.permissionMode===2 ? qsTr("Codex fallback enabled for the next run.") : win.permissionMode===1 ? qsTr("Antigravity · Trusted commands") : qsTr("Antigravity · Interactive approval"); opacity:0.8 }
            Button { visible:backend.busy; text:qsTr("Stop"); onClicked:backend.stop() }
            Button {
                id:go
                objectName:"go"
                text:win.pending ? qsTr("Paused") : backend.busy?qsTr("Running…"):qsTr("Go")
                highlighted:true
                enabled:!backend.busy && path.text.trim().length>0 && prompt.text.trim().length>0
                onClicked:{ log.text=""; backend.start(path.text.trim(),prompt.text.trim(),limit.value,win.launchTeam()); if(win.permissionMode===2)win.permissionMode=0 }
            }
        }
        RowLayout {
            Label {
                Layout.fillWidth:true
                wrapMode:Text.Wrap
                color:win.pending ? theme.accent : theme.foreground
                text:backend.terminal>0 || backend.state==="terminal" ? win.terminalHint :
                    win.monitorOnly ? qsTr("Watching saved tickets · Controls belong to the original run") :
                    win.loaded && backend.state==="idle" ? qsTr("Saved run loaded · Press Go to resume") :
                    backend.state==="approval" ? qsTr("Awaiting approval · Antigravity") : win.pending ? qsTr("Awaiting your decision · %1").arg(backend.state.slice(8)) :
                    ({"idle":"Ready · One ticket at a time per folder","running":"Running",
                      "terminal":"Opening the review terminal…",
                      "stopped":"Stopped · Go resumes this project","complete":"Complete",
                      "limit":"Ticket limit reached · Go continues","blocked":"Blocked · Answer the ticket shown below",
                      "failed":"Failed · Check the output below"})[backend.state] || backend.state
            }
            Button { visible:backend.terminal>0; text:qsTr("Show terminal"); onClicked:backend.focusTerminal() }
            Button { text:qsTr("New run"); onClicked:backend.newRun()
                ToolTip.visible:hovered
                ToolTip.text:qsTr("Open a second window for a separate project folder")
            }
        }
        RowLayout {
            visible:win.pending
            Button { text:qsTr("Retry"); onClicked:backend.respond("retry") }
            Button { visible:backend.state!=="pending:Pi"; text:qsTr("Review and resume"); onClicked:backend.respond("review") }
            Button { visible:backend.state!=="pending:Codex"; text:qsTr("Retry with Codex"); onClicked:fallback.open() }
        }
        ColumnLayout {
            visible: backend.tickets.length>0
            Layout.fillWidth:true
            spacing:5
            RowLayout {
                Label { text:qsTr("Ticket progress"); font.bold:true }
                Label { text:backend.boardId; opacity:0.65; font.pixelSize:12; Layout.fillWidth:true }
                Label { text:qsTr("%1 of %2 complete").arg(win.finishedCount).arg(backend.tickets.length); color:theme.accent }
            }
            ProgressBar { Layout.fillWidth:true; from:0; to:Math.max(1,backend.tickets.length); value:win.finishedCount }
            ListView {
                id:ticketList
                clip:true
                Layout.fillWidth:true
                Layout.fillHeight:win.monitorOnly
                Layout.preferredHeight:Math.min(5,count)*30
                Layout.minimumHeight:Math.min(2,count)*30
                model:backend.tickets
                ScrollBar.vertical:ScrollBar {}
                onModelChanged:Qt.callLater(function(){
                    let n=backend.tickets.findIndex(t=>t.name===backend.current)
                    if(n>=0 && n<ticketList.count) ticketList.positionViewAtIndex(n,ListView.Contain)
                })
                delegate:Rectangle {
                    required property var modelData
                    width:ticketList.width
                    height:30
                    color:modelData.name===backend.current?Qt.alpha(theme.accent,0.13):"transparent"
                    RowLayout {
                        anchors.fill:parent
                        anchors.leftMargin:9
                        anchors.rightMargin:15
                        Label {text:modelData.task; textFormat:Text.PlainText; font.family:"monospace"; Layout.preferredWidth:68; opacity:0.8}
                        Label {text:modelData.action; textFormat:Text.PlainText; Layout.fillWidth:true; elide:Text.ElideRight}
                        Label {
                            text:({"done":"✓  Complete","blocked":"Needs input","ready":"Waiting",
                                   "doing":win.pending?"Paused":backend.busy||backend.terminal?"In progress":"Unfinished"})[modelData.state]
                            color:modelData.state==="done"?theme.accent:theme.foreground
                        }
                    }
                }
            }
        }
        Rectangle {
            visible:!win.monitorOnly
            Layout.fillWidth:true
            Layout.preferredHeight:112
            Layout.minimumHeight:84
            color:Qt.alpha(theme.foreground,0.055)
            radius:theme.radius
            ScrollView {
                anchors.fill:parent

                anchors.margins:8
                TextArea {
                    id:log
                    textFormat:TextEdit.PlainText
                    readOnly:true
                    selectByMouse:true
                    font.family:"monospace"
                    font.pixelSize:13
                    wrapMode:TextEdit.Wrap
                    placeholderText:qsTr("Agent activity will appear here.")
                }
            }
        }
    }
}
