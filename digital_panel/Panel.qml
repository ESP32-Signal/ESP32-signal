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
        case "PATH": return "#ffbd35"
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
            y: 93; width: 1280; height: 380; color: "#65665f"
            Repeater {
                model: 80
                Rectangle {
                    required property int index
                    x: (index % 16) * 80 + 1; y: Math.floor(index / 16) * 76 + 1
                    width: 79; height: 75
                    gradient: Gradient {
                        GradientStop { position: 0; color: "#d3d2c8" }
                        GradientStop { position: 1; color: "#bfbfb6" }
                    }
                }
            }
            Repeater {
                model: edges
                Rectangle {
                    id: rail
                    required property var modelData
                    readonly property int slots: Math.max(1, Math.round(width / 80))
                    readonly property bool lit: scenario.path.includes(modelData.start)
                                                && scenario.path.includes(modelData.end)
                    x: modelData.x; y: modelData.y - 6
                    width: Math.hypot(modelData.dx, modelData.dy); height: 12
                    transformOrigin: Item.Left
                    rotation: Math.atan2(modelData.dy, modelData.dx) * 180 / Math.PI
                    color: "#191c1b"; antialiasing: true
                    Repeater {
                        model: rail.slots
                        Rectangle {
                            required property int index
                            x: (index + 0.5) * rail.width / rail.slots - 13
                            y: 3; radius: 3; width: 26; height: 6
                            color: rail.lit ? "#ffbd35" : "#50514d"
                        }
                    }
                }
            }
            Repeater {
                id: nodes
                model: root.rows
                Item {
                    id: node
                    required property int index
                    required property var modelData
                    property alias hitBox: area
                    readonly property string keyName: modelData.name
                    readonly property string kind: modelData.kind
                    readonly property string actual: modelData.actual
                    readonly property bool direction: kind === "direction"
                    readonly property bool isSignal: kind === "signal"
                    readonly property bool facesRight: modelData.facing === "right"
                    readonly property bool held: root.pressed.includes(keyName)
                    readonly property bool marked: root.testKeys.includes(keyName)
                    readonly property bool train: scenario.parked === keyName
                    readonly property bool locked: scenario.locks.includes(keyName)
                    readonly property bool activePath: scenario.path.includes(keyName)
                    x: modelData.x; y: modelData.y
                    Rectangle {
                        anchors.centerIn: parent
                        width: area.width; height: area.height
                        color: node.held ? "#5549bad6" : "transparent"
                        border.width: node.held || node.marked ? 3 : 2
                        border.color: node.marked ? "#7d3594" : "#00657e"
                        visible: node.held || node.marked || root.selected === node.index
                    }
                    Rectangle {
                        visible: node.kind === "track"
                        x: -width; y: -6; width: Math.min(node.x, 120); height: 12; color: "#191c1b"
                        Rectangle {
                            x: 36; y: 3; width: 35; height: 6; radius: 3
                            color: node.train ? "#ff4840" : node.activePath ? "#ffbd35" : "#50514d"
                        }
                    }
                    Rectangle {
                        visible: node.kind === "block" || node.kind === "shunt"
                        x: -23; y: -6; width: 46; height: 12; color: "#191c1b"
                        Rectangle {
                            anchors.centerIn: parent; width: 37; height: 7; radius: 3
                            color: node.actual === "OCCUPIED" ? "#ff443c" :
                                   node.actual === "FREE" ? (node.activePath ? "#ffbd35" : "#faf6dc") : "#50514d"
                        }
                    }
                    Item {
                        objectName: "signal-" + node.keyName
                        visible: node.isSignal
                        x: -32; y: node.facesRight ? 11 : -33
                        width: 64; height: 22
                        rotation: node.facesRight ? 0 : 180
                        Rectangle {
                            objectName: "foot-" + node.keyName
                            x: 1; y: 4; width: 4; height: 14; color: "#171b1b"
                        }
                        Rectangle { x: 4; y: 9; width: 25; height: 4; color: "#171b1b" }
                        Rectangle {
                            x: 25; y: 1; width: 38; height: 20; radius: 9; color: "#171b1b"
                            Rectangle {
                                x: 4; y: 4; width: 12; height: 12; radius: 6
                                color: node.actual === "HALT" ? "#ff443d" :
                                       node.actual === "FREI_REDUCED" ? "#ffdb45" : "#454742"
                            }
                            Rectangle {
                                x: 22; y: 4; width: 12; height: 12; radius: 6
                                color: node.actual === "FREI" || node.actual === "FREI_REDUCED" ?
                                       "#47f5a1" : node.actual === "SHUNTING" ? "white" : "#454742"
                            }
                            Label {
                                anchors.centerIn: parent; text: "?"; visible: node.actual === "UNKNOWN"
                                rotation: node.facesRight ? 0 : 180; font.bold: true
                            }
                        }
                    }
                    Rectangle {
                        visible: node.kind === "counter"
                        x: -5; y: -9; width: 10; height: 18
                        color: "#1d211f"; border.color: "#72736b"
                        Rectangle {
                            anchors.centerIn: parent; width: 5; height: 12
                            color: node.actual === "VALID" ? "#ade6bf" :
                                   node.actual === "UNKNOWN" ? "#626561" : "#ff9d24"
                        }
                    }
                    Loader {
                        active: node.direction
                        sourceComponent: DirectionField {
                            actual: node.actual
                            name: node.keyName
                            down: node.held
                            pending: node.modelData.order !== "–"
                        }
                    }
                    MosaicKey {
                        visible: node.kind === "point" || node.kind === "track"
                        x: -12; y: -12
                        down: node.held
                        marking: node.kind === "point" ? "#363934" : "#c94238"
                    }
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        visible: !node.direction
                        y: node.isSignal && !node.facesRight ? 11 : -33
                        width: tag.implicitWidth + 10; height: 19; color: "#f3f1e7"
                        Label {
                            id: tag
                            anchors.centerIn: parent; font.pixelSize: 13; font.bold: true
                            color: "#222623"; text: node.keyName
                        }
                    }
                    Label {
                        visible: !node.isSignal && !node.direction
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.horizontalCenterOffset: node.kind === "point" ? 12 : 0
                        y: node.kind === "point" ? 21 : 16
                        font.pixelSize: node.kind === "point" ? 11 : 12; font.bold: true
                        color: node.actual === "OCCUPIED" || node.actual === "FAULT" ? "#981f18" : "#242a27"
                        text: node.train ? "ZUG" : node.locked ? "Sperre" :
                              node.actual === "UNKNOWN" ? (node.modelData.label === "Unüberwacht" ? "–" : "?") :
                              node.actual === "PARTIAL" ? "Passage" : node.modelData.label
                    }
                    Rectangle {
                        x: 24; y: -29; width: 11; height: 11; radius: 6
                        color: "#00657e"; visible: !node.direction && node.modelData.order !== "–"
                    }
                    MouseArea {
                        id: area
                        anchors.centerIn: parent; width: 76; height: 72
                        onClicked: root.selected = node.index
                        cursorShape: Qt.PointingHandCursor
                    }
                }
            }
        }
        Rectangle {
            visible: root.simulation
            x: 401; y: 322; width: 399; height: 75
            color: "#26312e"
            Caption { x: 14; y: 6; text: "SIMULATION  ·  ANLAGENZUSTAND" }
            Label {
                x: 14; y: 24; width: 374; height: 46; wrapMode: Text.Wrap
                text: scenario.message; font.pixelSize: 17; font.bold: true
            }
        }
        Row {
            x: 401; y: 398; spacing: 1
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
                    width: 159; height: 75
                    color: "#919994"
                    MosaicKey {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 11
                        down: root.pressed.includes(simPad.keyName)
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 47
                        color: "#17201e"; font.bold: true; font.pixelSize: 14
                        text: simPad.modelData[0] === "fault" && scenario.fault ? "Störung beheben"
                            : simPad.modelData[0] === "link" && !scenario.online ? "Verbinden"
                            : simPad.modelData[1]
                    }
                }
            }
        }
        Row {
            x: 1; y: 474; spacing: 1
            Repeater {
                id: pads
                model: root.groups
                Rectangle {
                    id: pad
                    required property string modelData
                    property string keyName: "@" + modelData
                    readonly property Item hitBox: pad
                    width: 119; height: 70
                    color: root.pressed.includes(keyName) ? "#29728a" : "#386445"
                    readonly property bool marked: root.confirmed && root.testKeys.includes(keyName)
                    border.width: marked ? 3 : 1
                    border.color: marked ? "#d1a2ff" : "#26412e"
                    MosaicKey {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 9
                        down: root.pressed.includes(pad.keyName)
                    }
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 42
                        width: 62; height: 20; color: "#f3f1e7"
                        Label {
                            anchors.centerIn: parent; text: pad.modelData
                            color: "#1d221e"; font.bold: true; font.pixelSize: 14
                        }
                    }
                }
            }
            Rectangle {
                height: 70; width: 559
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
            x: 30; y: 557; spacing: 22
            Repeater {
                model: [["UNKNOWN","?  Unbekannt"],["FREE","━  Frei"],["OCCUPIED","━  Belegt"],
                        ["PATH","━  Fahrweg"],["MOVING","●  Langsamfahrt (mit Grün)"],["UNKNOWN","–  Unüberwacht"]]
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
