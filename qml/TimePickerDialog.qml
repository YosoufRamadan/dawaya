import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// Pick a time with three wheels: hour, minute, ص/م.
Dialog {
    id: dialog

    signal picked(string hhmm)

    modal: true
    anchors.centerIn: Overlay.overlay
    title: "اختار الميعاد"
    width: Math.min(340, Overlay.overlay ? Overlay.overlay.width - 32 : 340)

    function pad(n) { return n < 10 ? "0" + n : "" + n }

    onAboutToShow: {
        const now = new Date()
        const h = now.getHours()
        hours.currentIndex = (h % 12 === 0 ? 12 : h % 12) - 1
        minutes.currentIndex = Math.ceil(now.getMinutes() / 5) % 12
        period.currentIndex = h < 12 ? 0 : 1
    }

    onAccepted: {
        let h = hours.currentIndex + 1          // 1..12
        if (period.currentIndex === 0 && h === 12) h = 0
        else if (period.currentIndex === 1 && h !== 12) h += 12
        picked(pad(h) + ":" + pad(minutes.currentIndex * 5))
    }

    contentItem: RowLayout {
        LayoutMirroring.enabled: false   // keep "hour : minute" in reading order of digits
        spacing: 4

        Tumbler {
            id: hours
            Layout.fillWidth: true
            model: 12
            visibleItemCount: 3
            delegate: Label {
                required property int index
                text: index + 1
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.pixelSize: 28
                opacity: 1.0 - Math.abs(Tumbler.displacement) / 2
            }
        }
        Label {
            text: ":"
            font.pixelSize: 28
        }
        Tumbler {
            id: minutes
            Layout.fillWidth: true
            model: 12
            visibleItemCount: 3
            delegate: Label {
                required property int index
                text: dialog.pad(index * 5)
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.pixelSize: 28
                opacity: 1.0 - Math.abs(Tumbler.displacement) / 2
            }
        }
        Tumbler {
            id: period
            Layout.fillWidth: true
            model: ["ص", "م"]
            visibleItemCount: 3
            wrap: false
            delegate: Label {
                required property var modelData
                required property int index
                text: modelData
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.pixelSize: 26
                opacity: 1.0 - Math.abs(Tumbler.displacement) / 2
            }
        }
    }

    footer: DialogButtonBox {
        Button {
            text: "تمام"
            flat: true
            Material.foreground: Theme.pharmacy
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: "إلغاء"
            flat: true
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
