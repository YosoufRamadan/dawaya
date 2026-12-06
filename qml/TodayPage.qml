import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page

    signal addRequested()

    readonly property var doses: App.todayDoses

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 2 * Theme.gap
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            x: Theme.gap
            y: Theme.gap
            width: parent.width - 2 * Theme.gap
            spacing: 14

            // Date and progress
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8

                Label {
                    Layout.fillWidth: true
                    text: App.todayTitle
                    font.pixelSize: Theme.textTitle
                    font.weight: Font.Bold
                    color: Theme.ink
                    elide: Text.ElideRight
                }
                // Quick switch between صباحي and مسائي.
                ToolButton {
                    contentItem: Glyph {
                        name: Theme.dark ? "sun" : "moon"
                        size: Theme.px(22)
                        color: Theme.muted
                    }
                    onClicked: Theme.setMode(Theme.dark ? 1 : 2)
                    Accessible.name: Theme.dark ? "الوضع الصباحي" : "الوضع المسائي"
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                }
            }

            Label {
                visible: page.doses.length > 0
                text: App.takenToday === page.doses.length
                      ? "خدت كل أدوية النهارده"
                      : "خدت " + App.takenToday + " من " + page.doses.length
                font.pixelSize: Theme.textBody
                color: Theme.muted
            }

            // One small capsule per dose: filled once it's taken.
            Flow {
                visible: page.doses.length > 0
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: page.doses
                    Rectangle {
                        required property var modelData
                        width: 26
                        height: 12
                        radius: 6
                        color: modelData.status === "taken" ? Theme.pharmacy : "transparent"
                        border.width: 2
                        border.color: modelData.status === "taken" ? Theme.pharmacy
                                     : modelData.status === "missed" ? Theme.missed : Theme.line
                    }
                }
            }

            // Next dose
            Rectangle {
                visible: App.nextDose.name !== undefined
                Layout.fillWidth: true
                Layout.topMargin: 6
                implicitHeight: nextColumn.implicitHeight + 28
                radius: 14
                color: App.nextDose.status === "due" ? Theme.dueSoft : Theme.surface
                border.color: App.nextDose.status === "due" ? Theme.due : Theme.line
                border.width: 1

                ColumnLayout {
                    id: nextColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 16
                    spacing: 2

                    Label {
                        text: App.nextDose.status === "due" ? "ميعاده دلوقتي" : "الجاي"
                        font.pixelSize: Theme.textSmall
                        color: Theme.muted
                    }
                    Label {
                        Layout.fillWidth: true
                        text: (App.nextDose.name || "") + "، الساعة " + (App.nextDose.time || "")
                        font.pixelSize: Theme.textName
                        font.weight: Font.DemiBold
                        color: Theme.ink
                        wrapMode: Text.Wrap
                    }
                    Label {
                        visible: App.nextDose.status !== "due"
                        text: App.nextDose.statusText || ""
                        color: Theme.muted
                    }
                }
            }

            // Pill boxes running low
            Repeater {
                model: App.lowStock
                Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: lowColumn.implicitHeight + 24
                    radius: 14
                    color: Theme.dueSoft
                    border.color: Theme.due

                    ColumnLayout {
                        id: lowColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 14
                        spacing: 2
                        Label {
                            Layout.fillWidth: true
                            text: parent.parent.modelData.title
                            font.weight: Font.DemiBold
                            color: Theme.ink
                            wrapMode: Text.Wrap
                        }
                        Label {
                            Layout.fillWidth: true
                            text: parent.parent.modelData.body
                            font.pixelSize: Theme.textSmall
                            color: Theme.dueText
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }

            // Doses grouped by part of the day
            Repeater {
                model: page.doses

                ColumnLayout {
                    id: row
                    required property var modelData
                    required property int index

                    readonly property bool firstOfPart: index === 0 || page.doses[index - 1].part !== modelData.part

                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        visible: row.firstOfPart
                        text: row.modelData.part
                        font.pixelSize: Theme.textBody
                        font.weight: Font.DemiBold
                        color: Theme.muted
                        Layout.topMargin: 12
                    }

                    DoseCapsule {
                        Layout.fillWidth: true
                        dose: row.modelData
                        onToggled: taken => App.setTaken(row.modelData.key, taken)
                    }
                }
            }

            // Empty state
            ColumnLayout {
                visible: page.doses.length === 0
                Layout.fillWidth: true
                Layout.topMargin: 40
                spacing: 12

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: App.medications.length === 0
                          ? "لسه مفيش أدوية متسجلة."
                          : "مفيش أدوية النهارده."
                    font.pixelSize: Theme.textName
                    color: Theme.ink
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    visible: App.medications.length === 0
                    text: "ضيف الدوا ومواعيده، والتطبيق هيفكّرك قبل كل ميعاد بـ" + App.beforeMinutes
                          + " دقايق، وبعده بـ" + App.afterMinutes + " دقايق لو مأكدتش إنك أخدته."
                    color: Theme.muted
                }
                Button {
                    visible: App.medications.length === 0
                    Layout.alignment: Qt.AlignHCenter
                    text: "ضيف دوا"
                    highlighted: true
                    onClicked: page.addRequested()
                }
            }
        }
    }
}
