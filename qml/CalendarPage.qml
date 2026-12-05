import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// Month view: each day shows a small capsule colored by how that day went.
// Tap a day to see its doses (and mark a forgotten one as taken).
Item {
    id: page

    property int year: new Date().getFullYear()
    property int month: new Date().getMonth() + 1
    property string selected: App.todayIso

    property var cells: []
    property var dayDoses: []
    property var info: ({})

    function reload() {
        cells = App.monthDays(year, month)
        dayDoses = App.dosesFor(selected)
        info = App.dayInfo(selected)
    }

    function moveMonth(delta) {
        let m = month + delta
        let y = year
        if (m < 1) { m = 12; y -= 1 }
        if (m > 12) { m = 1; y += 1 }
        year = y
        month = m
        reload()
    }

    function goToday() {
        const now = new Date()
        year = now.getFullYear()
        month = now.getMonth() + 1
        selected = App.todayIso
        reload()
    }

    onSelectedChanged: reload()
    Component.onCompleted: reload()
    onVisibleChanged: if (visible) reload()

    Connections {
        target: App
        function onTodayChanged() { page.reload() }
        function onMedicationsChanged() { page.reload() }
    }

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
            spacing: 12

            // Month title with previous/next (previous is on the right in Arabic).
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8

                ToolButton {
                    text: "‹"   // shows as › (mirrored in Arabic layout)
                    font.pixelSize: Theme.px(30)
                    Material.foreground: Theme.ink
                    onClicked: page.moveMonth(-1)
                    Accessible.name: "الشهر اللي فات"
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: App.monthTitle(page.year, page.month)
                    font.pixelSize: Theme.textTitle
                    font.weight: Font.Bold
                    color: Theme.ink
                }
                ToolButton {
                    text: "›"
                    font.pixelSize: Theme.px(30)
                    Material.foreground: Theme.ink
                    onClicked: page.moveMonth(1)
                    Accessible.name: "الشهر الجاي"
                }
            }

            // Week day names, Saturday first.
            Grid {
                Layout.fillWidth: true
                columns: 7
                Repeater {
                    model: App.weekDays
                    Label {
                        required property var modelData
                        width: column.width / 7
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData.short
                        font.pixelSize: Theme.px(12)
                        color: Theme.muted
                    }
                }
            }

            Grid {
                Layout.fillWidth: true
                columns: 7

                Repeater {
                    model: page.cells

                    Item {
                        id: cell
                        required property var modelData
                        readonly property bool isSelected: modelData.date === page.selected
                        readonly property string dayState: modelData.state

                        width: column.width / 7
                        height: Theme.px(56)
                        opacity: modelData.inMonth ? 1 : 0.35

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 3
                            radius: 12
                            color: cell.isSelected ? Theme.pharmacySoft : "transparent"
                            border.width: cell.modelData.isToday ? 2 : 0
                            border.color: Theme.pharmacy
                        }

                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.top: parent.top
                            anchors.topMargin: Theme.px(8)
                            text: cell.modelData.day
                            font.pixelSize: Theme.textBody
                            font.weight: cell.modelData.isToday ? Font.Bold : Font.Normal
                            color: Theme.ink
                        }

                        // The day's capsule.
                        Rectangle {
                            visible: cell.dayState !== "none"
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: Theme.px(9)
                            width: Theme.px(20)
                            height: Theme.px(8)
                            radius: height / 2
                            color: cell.dayState === "all" ? Theme.pharmacy
                                 : cell.dayState === "some" ? Theme.due
                                 : "transparent"
                            border.width: 1.5
                            border.color: cell.dayState === "all" ? Theme.pharmacy
                                        : cell.dayState === "some" ? Theme.due
                                        : cell.dayState === "missed" ? Theme.missed
                                        : Theme.muted
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                page.selected = cell.modelData.date
                                if (!cell.modelData.inMonth) {
                                    const parts = cell.modelData.date.split("-")
                                    page.year = parseInt(parts[0])
                                    page.month = parseInt(parts[1])
                                    page.reload()
                                }
                            }
                        }
                    }
                }
            }

            // What the colors mean.
            Flow {
                Layout.fillWidth: true
                spacing: 14
                Repeater {
                    model: [
                        { label: "خدت كله", fill: Theme.pharmacy, edge: Theme.pharmacy },
                        { label: "نسيت حاجة", fill: Theme.due, edge: Theme.due },
                        { label: "مخدتش", fill: "transparent", edge: Theme.missed },
                        { label: "جاي", fill: "transparent", edge: Theme.muted }
                    ]
                    Row {
                        required property var modelData
                        spacing: 6
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.px(18)
                            height: Theme.px(7)
                            radius: height / 2
                            color: parent.modelData.fill
                            border.width: 1.5
                            border.color: parent.modelData.edge
                        }
                        Label {
                            text: parent.modelData.label
                            font.pixelSize: Theme.textSmall
                            color: Theme.muted
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 4
                height: 1
                color: Theme.line
            }

            // The selected day.
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: page.info.title || ""
                    font.pixelSize: Theme.textName
                    font.weight: Font.DemiBold
                    color: Theme.ink
                    wrapMode: Text.Wrap
                }
                Button {
                    visible: page.selected !== App.todayIso
                    text: "النهارده"
                    flat: true
                    Material.foreground: Theme.pharmacy
                    onClicked: page.goToday()
                }
            }
            Label {
                text: page.info.summary || ""
                color: Theme.muted
            }

            Repeater {
                model: page.dayDoses
                DoseCapsule {
                    required property var modelData
                    Layout.fillWidth: true
                    dose: modelData
                    onToggled: taken => App.setTaken(modelData.key, taken)
                }
            }
        }
    }
}
