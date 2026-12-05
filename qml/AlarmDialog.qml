import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// Desktop build: the alarm shows here while the app is open.
// On Android the alarm is a system notification instead.
Dialog {
    id: dialog

    property string doseKey

    function show(title, body, key) {
        titleLabel.text = title
        bodyLabel.text = body
        doseKey = key
        open()
    }

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(360, Overlay.overlay ? Overlay.overlay.width - 32 : 360)
    padding: 24

    background: Rectangle {
        radius: 20
        color: Theme.surface
        border.color: Theme.due
        border.width: 2
    }

    contentItem: ColumnLayout {
        spacing: 10
        Label {
            id: titleLabel
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.pixelSize: Theme.textName + 2
            font.weight: Font.Bold
            color: Theme.ink
        }
        Label {
            id: bodyLabel
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.muted
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 12
            spacing: 8
            Button {
                visible: dialog.doseKey.length > 0
                Layout.fillWidth: true
                text: "أخدته"
                highlighted: true
                onClicked: {
                    App.setTaken(dialog.doseKey, true)
                    dialog.close()
                }
            }
            Button {
                visible: dialog.doseKey.length > 0
                Layout.fillWidth: true
                text: "أجّل " + App.snoozeMinutes + " دقايق"
                flat: true
                Material.foreground: Theme.ink
                onClicked: {
                    App.snooze(dialog.doseKey, titleLabel.text, bodyLabel.text)
                    dialog.close()
                }
            }
            Button {
                visible: dialog.doseKey.length === 0
                Layout.fillWidth: true
                text: "تمام"
                flat: true
                onClicked: dialog.close()
            }
        }
    }
}
