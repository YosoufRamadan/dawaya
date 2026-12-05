import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page

    signal editRequested(string medId)
    signal shareRequested()
    signal importRequested()

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: App.medications
        spacing: 10
        topMargin: Theme.gap
        bottomMargin: 96
        leftMargin: Theme.gap
        rightMargin: Theme.gap
        boundsBehavior: Flickable.StopAtBounds

        header: RowLayout {
            width: list.width - 2 * Theme.gap
            spacing: 4
            Label {
                Layout.fillWidth: true
                bottomPadding: 12
                topPadding: 8
                text: "أدويتي"
                font.pixelSize: Theme.textTitle
                font.weight: Font.Bold
                color: Theme.ink
            }
            Button {
                visible: list.count > 0
                text: "شارك"
                flat: true
                Material.foreground: Theme.pharmacy
                onClicked: page.shareRequested()
            }
            Button {
                text: "استيراد"
                flat: true
                Material.foreground: Theme.pharmacy
                onClicked: page.importRequested()
            }
        }

        delegate: ItemDelegate {
            id: card
            required property var modelData

            width: list.width - 2 * Theme.gap
            padding: 16
            onClicked: page.editRequested(modelData.id)

            background: Rectangle {
                radius: 14
                color: card.down ? Theme.pressed : Theme.surface
                border.color: Theme.line
            }

            contentItem: RowLayout {
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    opacity: card.modelData.active ? 1 : 0.5

                    Label {
                        Layout.fillWidth: true
                        text: card.modelData.name
                        font.pixelSize: Theme.textName
                        font.weight: Font.DemiBold
                        color: Theme.ink
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: [card.modelData.dosage, card.modelData.notes].filter(s => s && s.length).join("، ")
                        font.pixelSize: Theme.textSmall
                        color: Theme.muted
                        elide: Text.ElideRight
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: card.modelData.timesText
                            Rectangle {
                                required property string modelData
                                width: timeText.implicitWidth + 20
                                height: Theme.px(30)
                                radius: height / 2
                                color: Theme.pharmacySoft
                                Label {
                                    id: timeText
                                    anchors.centerIn: parent
                                    text: parent.modelData
                                    font.pixelSize: Theme.textSmall
                                    font.weight: Font.DemiBold
                                    color: Theme.pharmacy
                                }
                            }
                        }
                    }
                    Label {
                        text: card.modelData.active ? card.modelData.daysText : "متوقف مؤقتاً"
                        font.pixelSize: Theme.textSmall
                        color: Theme.muted
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        wrapMode: Text.Wrap
                        text: card.modelData.courseText
                        font.pixelSize: Theme.textSmall
                        color: Theme.muted
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        wrapMode: Text.Wrap
                        text: card.modelData.stockText
                        font.pixelSize: Theme.textSmall
                        font.weight: card.modelData.stockLow ? Font.DemiBold : Font.Normal
                        color: card.modelData.stockLow ? Theme.dueText : Theme.muted
                    }
                }

                Switch {
                    checked: card.modelData.active
                    onToggled: App.setMedicationActive(card.modelData.id, checked)
                    ToolTip.visible: hovered
                    ToolTip.text: checked ? "المنبهات شغالة" : "المنبهات متوقفة"
                }
            }
        }

        Label {
            anchors.centerIn: parent
            width: parent.width - 4 * Theme.gap
            visible: list.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: "لسه مفيش أدوية. دوس + عشان تضيف أول دوا."
            color: Theme.muted
            font.pixelSize: Theme.textName
        }
    }

    RoundButton {
        anchors.left: parent.left   // bottom-left in Arabic layout
        anchors.bottom: parent.bottom
        anchors.margins: 20
        width: Theme.px(64)
        height: Theme.px(64)
        highlighted: true
        text: "+"
        font.pixelSize: Theme.px(30)
        onClicked: page.editRequested("")
        Accessible.name: "ضيف دوا"
    }
}
