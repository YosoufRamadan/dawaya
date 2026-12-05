import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// Pick medicines and send them as one list (WhatsApp and the like).
Dialog {
    id: dialog

    signal copied() // desktop: the list went to the clipboard instead of a share sheet

    property var chosen: ({})   // medId -> true
    readonly property int chosenCount: Object.keys(chosen).filter(k => chosen[k]).length

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(400, Overlay.overlay ? Overlay.overlay.width - 24 : 400)
    height: Math.min(implicitHeight, Overlay.overlay ? Overlay.overlay.height - 80 : implicitHeight)
    title: "شارك قايمة أدوية"
    padding: 16

    onAboutToShow: {
        const all = {}
        for (const m of App.medications)
            all[m.id] = !m.courseDone
        chosen = all
    }

    contentItem: ColumnLayout {
        spacing: 8

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "اختار الأدوية اللي عايز تبعتها. اللي هيستلمها يقدر يقرا القايمة، ولو عنده دوايا يضيفها بضغطة. عدد الحبوب اللي عندك مش بيتبعت."
            font.pixelSize: Theme.textSmall
            color: Theme.muted
        }

        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, Theme.px(320))
            clip: true
            model: App.medications
            delegate: CheckDelegate {
                required property var modelData
                width: ListView.view.width
                text: modelData.name + "   " + modelData.timesText.join(" و ")
                font.pixelSize: Theme.textBody
                checked: dialog.chosen[modelData.id] === true
                onToggled: {
                    const next = Object.assign({}, dialog.chosen)
                    next[modelData.id] = checked
                    dialog.chosen = next
                }
            }
        }
    }

    footer: DialogButtonBox {
        Button {
            text: dialog.chosenCount > 0 ? "شارك (" + dialog.chosenCount + ")" : "شارك"
            enabled: dialog.chosenCount > 0
            highlighted: true
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: "إلغاء"
            flat: true
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }

    onAccepted: {
        const ids = Object.keys(chosen).filter(k => chosen[k])
        if (!App.shareMedications(ids))
            copied()
    }
}
