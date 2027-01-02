import QtQuick

Rectangle {
    id: root
    required property QtObject displayModel
    required property var edges
    required property int station
    required property int line
    required property bool simulation
    property var scenario: ({online:false, path:[], locks:[], message:""})
    required property bool preview
    required property var groups
    required property bool devMouse
    property var pressed: []
    property int testCount: 0
    property var testKeys: []
    readonly property bool confirmed: testKeys.length > 0
    property string feedback: ""
    function hit(x, y) {
        let found = ""
        for (let list of [nodes, pads, simButtons]) {
            for (let i = 0; i < list.count; ++i) {
                let item = list.itemAt(i)
                let box = item.hitBox
                if (box.contains(box.mapFromItem(root, x, y))) {
                    if (found) return ""
                    found = item.keyName
                }
            }
        }
        return found
    }
    property int selected: 0
    readonly property var rows: displayModel ? displayModel.rows : []
    readonly property var detail: rows[selected] || ({})
    width: 1280
    height: 720
    color: "#0d151e"
    focus: true
    Keys.onEscapePressed: Window.window.close()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_F11)
            Window.window.visibility = Window.window.visibility === Window.FullScreen
                ? Window.Windowed : Window.FullScreen
    }

    function ink(value) {
        switch (value) {
        case "UNKNOWN": return "#8999aa"
        case "FAULT": return "#ffac47"
        case "OCCUPIED": case "HALT": return "#ff616b"
        case "FREI": case "VALID": return "#51e3a8"
        case "FREI_REDUCED": case "MOVING": case "PARTIAL":
        case "CHANGE_PENDING": case "DRAIN_A_TO_B": case "DRAIN_B_TO_A": return "#ffdc67"
        default: return "#eaf4ff"
        }
    }

    component Label: Text {
        color: "#eaf4ff"
        font.family: "DejaVu Sans"
        font.pixelSize: 16
        verticalAlignment: Text.AlignVCenter
        textFormat: Text.PlainText
    }
    component Caption: Label {
        color: "#9bacbd"
        font.pixelSize: 13
        font.letterSpacing: 1.3
        font.bold: true
    }
    Item {
        width: 1280
        height: 720
        anchors.centerIn: parent
        scale: Math.min(root.width / width, root.height / height)
        Label { x: 40; y: 29; text: "Bahnhof " + station + "   /   Strecke " + line; font.pixelSize: 27; font.bold: true }
        Caption { x: 620; y: 39; text: (devMouse ? "ENTWICKLUNG · MAUS" : "MULTITOUCH") + (simulation ? "  ·  LOKAL" : "  ·  BUS OFFLINE") }
        Rectangle {
            x: 985; y: 25; width: 255; height: 42; radius: 6
            color: preview ? "#513b22" : "#233342"
            Caption {
                anchors.centerIn: parent
                text: simulation ? (scenario.online ? "SIMULATION" : "SIMULATION · AUSFALL") : preview ? "VORSCHAU  ·  TESTDATEN" : "KEINE VERBINDUNG"
                color: preview ? "#ffcd76" : "#c2cfde"
            }
        }
        Rectangle {
            y: 93; width: 1280; height: 378; color: "#15212d"
            Repeater {
                model: edges
                Rectangle {
                    required property var modelData
                    x: modelData.x; y: modelData.y - 3
                    width: Math.hypot(modelData.dx, modelData.dy); height: 6
                    transformOrigin: Item.Left
                    rotation: Math.atan2(modelData.dy, modelData.dx) * 180 / Math.PI
                    color: scenario.path.includes(modelData.start) && scenario.path.includes(modelData.end)
                           ? "#62dafa" : "#556577"
                    antialiasing: true
                }
            }
            Repeater {
                id: nodes
                model: root.rows
                Item {
                    id: node
                    property alias hitBox: area
                    property string keyName: modelData.name
                    Rectangle {
                        anchors.centerIn: parent
                        width: area.width; height: node.kind === "track" ? 36 : 52
                        radius: 8
                        color: root.pressed.includes(node.keyName) ? "#295968" : "transparent"
                        border.width: 3
                        border.color: root.confirmed ? "#d1a2ff" : "#62dafa"
                        visible: root.pressed.includes(node.keyName) ||
                                 (root.confirmed && root.testKeys.includes(node.keyName))
                    }
                    required property int index
                    required property var modelData
                    readonly property string kind: modelData.kind
                    readonly property string actual: modelData.actual
                    readonly property color tone: root.ink(actual)
                    readonly property bool direction: kind === "direction"
                    readonly property bool counter: kind === "counter"
                    readonly property bool section: ["track","block","shunt"].includes(kind)
                    x: modelData.x; y: modelData.y
                    Rectangle {
                        width: node.direction ? 260 : 62; height: node.kind === "track" ? 32 : 50
                        anchors.centerIn: parent
                        radius: 7; color: "transparent"; border.width: 2; border.color: "#62dafa"
                        visible: root.selected === node.index && !root.testKeys.includes(node.keyName)
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: node.kind === "track" ? -42 : -56; font.bold: true; font.pixelSize: 16
                        text: (node.direction ? "Fahrtrichtung  ·  " : "") + node.modelData.name
                        color: root.selected === node.index ? "#62dafa" : "#dce6ef"
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: node.direction ? 246 : node.section ? 54 : 36
                        height: node.direction ? 38 : node.section ? 20 : 36
                        radius: node.kind === "signal" ? 18 : 4
                        color: node.section && node.actual !== "UNKNOWN" ? node.tone : "#101a24"
                        border.color: node.tone; border.width: 2
                        Label {
                            anchors.centerIn: parent
                            font.bold: true
                            color: node.section && node.actual !== "UNKNOWN" ? "#101a24" : node.tone
                            text: {
                                if (node.direction) return node.modelData.label
                                if (node.actual === "UNKNOWN") return node.modelData.source === "Nicht überwacht" ? "–" : "?"
                                if (node.section) return node.actual === "FREE" ? "F" : node.actual === "FAULT" ? "!" : "B"
                                return ({STRAIGHT:"━", DIVERGING:"╱", MOVING:"↔", FAULT:"!",
                                         HALT:"H", FREI:"F", FREI_REDUCED:"L", SHUNTING:"V",
                                         VALID:"✓", PARTIAL:"½"})[node.actual]
                            }
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: node.counter ? -77 : node.kind === "track" ? 23 : 30; font.pixelSize: 14; color: node.tone
                        visible: !node.direction
                        text: node.actual === "UNKNOWN" && node.modelData.label === "Unbekannt" ? "?" : node.modelData.label
                    }
                    Rectangle {
                        x: 14; y: -24; width: 12; height: 12; radius: 6
                        color: "#62dafa"; visible: node.modelData.order !== "–"
                    }
                    Label {
                        visible: scenario.parked === node.keyName || scenario.locks.includes(node.keyName)
                        x: node.kind === "track" ? -76 : -40
                        y: node.kind === "track" ? -9 : 50
                        text: scenario.parked === node.keyName ? "ZUG" : "GESPERRT"
                        color: "#62dafa"; font.bold: true; font.pixelSize: 13
                    }
                    MouseArea {
                        id: area
                        anchors.centerIn: parent; width: node.direction ? 260 : 66; height: 94
                        onClicked: root.selected = node.index
                        cursorShape: Qt.PointingHandCursor
                    }
                }
            }
        }
        Rectangle {
            visible: root.simulation
            x: 365; y: 289; width: 410; height: 100; radius: 8
            color: "#213443"
            Caption { x: 16; y: 13; text: "SIMULATION  ·  ANLAGENZUSTAND" }
            Label {
                x: 16; y: 33; width: 380; height: 56; wrapMode: Text.Wrap
                text: scenario.message; font.pixelSize: 19; font.bold: true
            }
        }
        Row {
            x: 365; y: 405; spacing: 10
            Repeater {
                id: simButtons
                model: root.simulation ? [
                    ["train", "Zug einsetzen"], ["fault", "AZ-Störung"],
                    ["link", "Bus trennen"], ["reset", "Reset Übung"]
                ] : []
                Rectangle {
                    id: simPad
                    required property var modelData
                    property string keyName: "@sim:" + modelData[0]
                    readonly property Item hitBox: simPad
                    width: 200; height: 50; radius: 6
                    color: "#2b4253"; border.color: "#547487"
                    Label {
                        anchors.centerIn: parent
                        text: simPad.modelData[0] === "fault" && scenario.fault ? "Störung beheben"
                            : simPad.modelData[0] === "link" && !scenario.online ? "Verbinden"
                            : simPad.modelData[1]
                    }
                }
            }
        }
        Row {
            x: 40; y: 481; spacing: 12
            Repeater {
                id: pads
                model: root.groups
                Rectangle {
                    id: pad
                    required property string modelData
                    property string keyName: "@" + modelData
                    readonly property Item hitBox: pad
                    width: 108; height: 54; radius: 7
                    color: root.pressed.includes(keyName) ? "#29728a" : "#233545"
                    readonly property bool marked: root.confirmed && root.testKeys.includes(keyName)
                    border.width: marked ? 3 : 1
                    border.color: marked ? "#d1a2ff" : (root.preview || root.simulation) ? "#599ab2" : "#425361"
                    Label { anchors.centerIn: parent; text: pad.modelData; font.bold: true }
                }
            }
            Rectangle {
                height: 54; width: 480; radius: 7
                color: root.confirmed ? "#50356e" : "#203343"
                Label {
                    anchors.centerIn: parent
                    width: parent.width - 18
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    font.pixelSize: 19; font.bold: true
                    text: root.confirmed ? "Erkannt #" + root.testCount + " · " + root.feedback
                                         : root.feedback
                }
            }
        }
        Row {
            x: 40; y: 550; spacing: 35
            Repeater {
                model: [["UNKNOWN","?  Unbekannt"],["FREE","F  Frei"],["OCCUPIED","B  Belegt"],
                        ["FAULT","!  Störung"],["MOVING","Übergang"],["UNKNOWN","–  Unüberwacht"]]
                Label {
                    required property var modelData
                    text: modelData[1]; color: root.ink(modelData[0])
                }
            }
            Label { text: "●  Auftrag offen"; color: "#62dafa" }
        }
        Rectangle {
            x: 40; y: 592; width: 1200; height: 110; radius: 10; color: "#1c2b39"
            Row {
                x: 26; y: 21
                Repeater {
                    model: [["DIAGNOSE",detail.title + " " + detail.name],["QUELLE",detail.source],
                            ["IST",detail.label],["SOLL",detail.target],["AUFTRAG",detail.order]]
                    Column {
                        required property int index
                        required property var modelData
                        width: index === 0 ? 295 : 210; spacing: 15
                        Caption { text: modelData[0] }
                        Label {
                            text: modelData[1] || ""; font.pixelSize: 20; font.bold: true
                            color: index === 2 ? root.ink(detail.actual) : "#eaf4ff"
                        }
                    }
                }
            }
        }
    }
}
