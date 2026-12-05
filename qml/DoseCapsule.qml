import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes

// One dose drawn as a capsule: the time half takes the status color, the other half is white.
Item {
    id: capsule

    required property var dose
    signal toggled(bool taken)

    readonly property bool taken: dose.status === "taken"
    readonly property bool canToggle: dose.canToggle !== false
    readonly property color tone: Theme.statusColor(dose.status)

    implicitHeight: Math.max(Theme.px(84), body.implicitHeight + 24)

    Rectangle {
        id: shell
        anchors.fill: parent
        radius: height / 2
        color: Theme.surface
        border.color: capsule.dose.status === "due" ? Theme.due : Theme.line
        border.width: capsule.dose.status === "due" ? 2 : 1
        clip: true

        // Time half (on the right in Arabic layout).
        Rectangle {
            id: timeHalf
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.margins: shell.border.width
            width: Theme.px(112)
            radius: height / 2
            color: Theme.statusSoft(capsule.dose.status)

            // Square off the inner edge so the two halves meet in a straight seam.
            Rectangle {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: parent.radius
                color: parent.color
            }

            Label {
                anchors.centerIn: parent
                text: capsule.dose.time
                font.pixelSize: Theme.textTime
                font.weight: Font.Bold
                color: capsule.dose.status === "due" ? Theme.ink : capsule.tone
            }
        }

        RowLayout {
            id: body
            anchors.left: timeHalf.right
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                Label {
                    Layout.fillWidth: true
                    text: capsule.dose.name
                    font.pixelSize: Theme.textName
                    font.weight: Font.DemiBold
                    font.strikeout: capsule.taken
                    color: capsule.taken ? Theme.muted : Theme.ink
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: [capsule.dose.dosage, capsule.dose.notes].filter(s => s && s.length).join("، ")
                    font.pixelSize: Theme.textSmall
                    color: Theme.muted
                    elide: Text.ElideRight
                }
                Label {
                    text: capsule.dose.statusText
                    font.pixelSize: Theme.textSmall
                    font.weight: Font.DemiBold
                    color: capsule.dose.status === "due" ? Theme.dueText : capsule.tone
                }
            }

            // Taken button: a round check that fills in.
            RoundButton {
                id: check
                visible: capsule.canToggle
                Layout.preferredWidth: Theme.px(56)
                Layout.preferredHeight: Theme.px(56)
                flat: !capsule.taken
                Material.background: capsule.taken ? Theme.pharmacy : "transparent"
                text: capsule.taken ? "" : "أخدته"
                font.pixelSize: Theme.textSmall
                font.weight: Font.Bold
                Material.foreground: Theme.pharmacy
                onClicked: capsule.toggled(!capsule.taken)
                Accessible.name: capsule.taken ? "اتاخد، دوس تاني للإلغاء" : "أخدته"

                // Check mark drawn as a shape so it always takes the theme color.
                Shape {
                    visible: capsule.taken
                    anchors.centerIn: parent
                    width: Theme.px(24)
                    height: Theme.px(24)
                    ShapePath {
                        strokeColor: Theme.pharmacyInk
                        strokeWidth: Math.max(2.5, Theme.px(3))
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        startX: 0.15 * Theme.px(24); startY: 0.52 * Theme.px(24)
                        PathLine { x: 0.40 * Theme.px(24); y: 0.76 * Theme.px(24) }
                        PathLine { x: 0.86 * Theme.px(24); y: 0.26 * Theme.px(24) }
                    }
                }

                ToolTip.visible: hovered && capsule.taken
                ToolTip.text: "دوس تاني لو مكنتش أخدته"
            }
        }
    }
}
