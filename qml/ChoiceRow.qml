import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// A row of buttons where exactly one is chosen.
RowLayout {
    id: row

    property var options: []   // [{ text: "...", value: ... }]
    property var current
    signal chosen(var value)

    spacing: 6

    Repeater {
        model: row.options
        Button {
            id: choice
            required property var modelData
            readonly property bool on: modelData.value === row.current

            Layout.fillWidth: true
            Layout.preferredWidth: 1   // equal widths
            text: modelData.text
            flat: !on
            Material.background: on ? Theme.pharmacy : Theme.surface
            onClicked: row.chosen(modelData.value)

            contentItem: Label {
                text: choice.text
                font: choice.font
                color: choice.on ? Theme.pharmacyInk : Theme.ink
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
        }
    }
}
