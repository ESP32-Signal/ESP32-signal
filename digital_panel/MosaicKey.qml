import QtQuick

// Raised push-button with a separate cap and inset colour marking.
Item {
    property color marking: "#c5c6b8"
    property bool down: false
    width: 25; height: 25
    Rectangle {
        x: 2; y: 3; width: 24; height: 24; radius: 12; color: "#740f1313"
    }
    Rectangle {
        x: parent.down ? 1 : 0; y: parent.down ? 2 : 0
        width: 24; height: 24; radius: 12
        border.color: "#505151"
        gradient: Gradient {
            GradientStop { position: 0; color: "#fffff2" }
            GradientStop { position: 1; color: "#919289" }
        }
        Rectangle {
            anchors.centerIn: parent; width: 16; height: 16; radius: 8
            color: parent.parent.marking
            border.color: "#777970"
        }
    }
}
