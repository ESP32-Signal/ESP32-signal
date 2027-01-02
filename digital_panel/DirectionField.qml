import QtQuick

// The origin is the centre of the black track band.
Item {
    id: field
    required property string actual
    required property string name
    required property bool down
    required property bool pending
    readonly property bool draining: actual === "DRAIN_A_TO_B" || actual === "DRAIN_B_TO_A"

    component ArrowLamp: Canvas {
        required property bool lit
        width: 21; height: 15
        antialiasing: true
        onLitChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.beginPath()
            ctx.moveTo(1, 1)
            ctx.lineTo(width - 1, height / 2)
            ctx.lineTo(1, height - 1)
            ctx.closePath()
            ctx.fillStyle = lit ? "#ffbe24" : "#76766e"
            ctx.fill()
            ctx.strokeStyle = "#191b19"
            ctx.lineWidth = 2
            ctx.stroke()
        }
    }
    ArrowLamp {
        objectName: "toB"
        x: 14; y: -30
        lit: field.actual === "A_TO_B"
    }
    ArrowLamp {
        objectName: "toA"
        x: -35; y: 15; rotation: 180
        lit: field.actual === "B_TO_A"
    }
    Rectangle {
        x: -1; y: -28; width: 12; height: 12; radius: 6
        border.color: "#222422"; border.width: 2
        color: field.actual === "FAULT" ? "#ff443c" :
               field.pending || field.draining || field.actual === "CHANGE_PENDING" ?
               "#ffbe24" : "#85847a"
    }
    Rectangle {
        x: -35; y: -31; width: 30; height: 18
        color: "#aaa99f"; border.color: "#84847a"
        Text {
            anchors.centerIn: parent
            font.pixelSize: 12; font.bold: true; color: "#20231f"
            text: field.actual === "UNKNOWN" ? "?" : field.actual === "FAULT" ? "!" :
                  field.draining ? (field.actual === "DRAIN_A_TO_B" ? "R→" : "R←") :
                  field.actual === "CHANGE_PENDING" ? "↔" : field.actual === "NEUTRAL" ? "N" : ""
        }
    }
    Rectangle {
        x: -12; y: 14; width: 24; height: 16; color: "#f3f1e7"
        Text {
            anchors.centerIn: parent
            font.pixelSize: 12; font.bold: true; color: "#222623"; text: field.name
        }
    }
    MosaicKey { x: 12; y: 9; down: field.down }
}
