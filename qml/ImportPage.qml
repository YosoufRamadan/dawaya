import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// Add medicines from a list someone shared (pasted from WhatsApp or shared into the app).
Page {
    id: page

    property string initialText: ""
    property var items: []
    property var chosen: []   // indexes into items
    property string error: ""

    signal done(int added)

    background: Rectangle { color: Theme.foil }

    function read(text) {
        input.text = text
        const result = App.readSharedList(text)
        error = result.error
        items = result.items
        // Medicines you already have start unticked.
        chosen = items.map((item, i) => item.exists ? -1 : i).filter(i => i >= 0)
    }

    function toggle(index, on) {
        const next = chosen.filter(i => i !== index)
        if (on)
            next.push(index)
        chosen = next
    }

    Component.onCompleted: {
        if (initialText.length > 0)
            read(initialText)
        else if (App.looksLikeSharedList(App.clipboardText()))
            read(App.clipboardText())
    }

    header: ToolBar {
        Material.background: Theme.foil
        Material.elevation: 0
        RowLayout {
            anchors.fill: parent
            ToolButton {
                text: "رجوع"
                Material.foreground: Theme.pharmacy
                onClicked: page.done(0)
            }
            Label {
                Layout.fillWidth: true
                text: "استيراد قايمة أدوية"
                font.pixelSize: Theme.textName
                font.weight: Font.Bold
                color: Theme.ink
            }
        }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            x: Theme.gap
            y: 8
            width: parent.width - 2 * Theme.gap
            spacing: 12

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "الأسهل: اضغط على اللينك اللي في رسالة القايمة، والأدوية تتضاف لوحدها. ولو مفتحش التطبيق: انسخ الرسالة أو اللينك والصقه هنا."
                color: Theme.muted
                font.pixelSize: Theme.textSmall
            }

            TextArea {
                id: input
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.px(110)
                placeholderText: "الصق رسالة القايمة هنا"
                wrapMode: TextEdit.Wrap
                font.pixelSize: Theme.textSmall
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Button {
                    Layout.fillWidth: true
                    text: "الصق"
                    flat: true
                    Material.foreground: Theme.pharmacy
                    onClicked: page.read(App.clipboardText())
                }
                Button {
                    Layout.fillWidth: true
                    text: "اقرا القايمة"
                    highlighted: true
                    onClicked: page.read(input.text)
                }
            }

            Label {
                visible: page.error.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: page.error
                color: Theme.missed
                font.weight: Font.DemiBold
            }

            Label {
                visible: page.items.length > 0
                text: "في القايمة " + page.items.length + (page.items.length === 1 ? " دوا" : " أدوية")
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 6
            }

            Repeater {
                model: page.items
                Rectangle {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property bool on: page.chosen.indexOf(index) !== -1

                    Layout.fillWidth: true
                    implicitHeight: rowLayout.implicitHeight + 24
                    radius: 14
                    color: Theme.surface
                    border.color: on ? Theme.pharmacy : Theme.line

                    RowLayout {
                        id: rowLayout
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 14
                        spacing: 10

                        CheckBox {
                            checked: row.on
                            onToggled: page.toggle(row.index, checked)
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                Layout.fillWidth: true
                                text: row.modelData.name
                                font.pixelSize: Theme.textName
                                font.weight: Font.DemiBold
                                color: Theme.ink
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                visible: text.length > 0
                                text: row.modelData.details
                                font.pixelSize: Theme.textSmall
                                color: Theme.muted
                                wrapMode: Text.Wrap
                            }
                            Label {
                                Layout.fillWidth: true
                                text: row.modelData.when
                                font.pixelSize: Theme.textSmall
                                color: Theme.pharmacy
                                wrapMode: Text.Wrap
                            }
                            Label {
                                visible: row.modelData.exists
                                text: "الدوا ده عندك بنفس الاسم"
                                font.pixelSize: Theme.textSmall
                                color: Theme.dueText
                            }
                        }
                    }
                }
            }

            Button {
                visible: page.items.length > 0
                enabled: page.chosen.length > 0
                Layout.fillWidth: true
                Layout.topMargin: 8
                text: page.chosen.length === 0 ? "اختار دوا عشان تضيفه"
                    : page.chosen.length === 1 ? "ضيف الدوا" : "ضيف " + page.chosen.length + " أدوية"
                highlighted: true
                font.pixelSize: Theme.textName
                onClicked: page.done(App.importSharedList(page.chosen))
            }
        }
    }
}
