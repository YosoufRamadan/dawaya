import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// A shared list that came in through its link was just added: say what, and offer to undo.
Dialog {
    id: dialog

    property var added: []
    property var skipped: []

    function show(addedNames, skippedNames) {
        added = addedNames
        skipped = skippedNames
        open()
    }

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(380, Overlay.overlay ? Overlay.overlay.width - 32 : 380)
    padding: 24

    background: Rectangle {
        radius: 20
        color: Theme.surface
        border.color: Theme.pharmacy
        border.width: 2
    }

    contentItem: ColumnLayout {
        spacing: 8
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.pixelSize: Theme.textName + 2
            font.weight: Font.Bold
            color: Theme.ink
            text: dialog.added.length === 0 ? "الأدوية دي عندك بالفعل"
                : dialog.added.length === 1 ? "اتضاف دوا جديد بمواعيده ومنبهاته"
                : "اتضافت " + dialog.added.length + " أدوية بمواعيدها ومنبهاتها"
        }
        Repeater {
            model: dialog.added
            Label {
                required property string modelData
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.ink
                text: "• " + modelData
            }
        }
        Label {
            visible: dialog.skipped.length > 0
            Layout.fillWidth: true
            Layout.topMargin: 4
            wrapMode: Text.Wrap
            color: Theme.muted
            text: (dialog.added.length > 0 ? "ومضفتش دول عشان موجودين عندك: " : "")
                  + dialog.skipped.join("، ")
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 12
            spacing: 8
            Button {
                Layout.fillWidth: true
                text: "تمام"
                highlighted: true
                onClicked: dialog.close()
            }
            Button {
                visible: dialog.added.length > 0
                Layout.fillWidth: true
                text: "تراجع"
                flat: true
                Material.foreground: Theme.ink
                onClicked: {
                    App.undoLastImport()
                    dialog.close()
                }
            }
        }
    }
}
