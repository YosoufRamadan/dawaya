import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Page {
    id: editor

    property string medId: ""
    readonly property bool isNew: medId === ""

    property var times: []        // "HH:mm" strings
    property int days: 0x7F
    property bool active: true

    // Pill box: stock is kept in halves so half pills work.
    property bool trackStock: false
    property int stockHalves: 20
    property real perDose: 1

    // Course length in days, 0 = no end.
    property int courseDays: 0
    property string startIso: ""

    signal done()

    background: Rectangle { color: Theme.foil }

    Component.onCompleted: {
        if (isNew)
            return
        const m = App.medication(medId)
        nameField.text = m.name
        dosageField.text = m.dosage
        notesField.text = m.notes
        times = m.times
        days = m.days
        active = m.active
        trackStock = m.stock >= 0
        if (trackStock)
            stockHalves = Math.round(m.stock * 2)
        perDose = m.perDose
        courseDays = m.courseDays
        startIso = m.startDate
    }

    function addTime(hhmm) {
        if (times.indexOf(hhmm) !== -1)
            return
        const list = times.slice()
        list.push(hhmm)
        list.sort()
        times = list
    }

    function removeTime(hhmm) {
        times = times.filter(t => t !== hhmm)
    }

    function scrollToEnd() {
        flick.contentY = Math.max(0, flick.contentHeight - flick.height)
    }

    function toggleDay(day) {
        days = days ^ (1 << (day - 1))
    }

    function save() {
        const error = App.saveMedication({
            id: medId,
            name: nameField.text,
            dosage: dosageField.text,
            notes: notesField.text,
            times: times,
            days: days,
            active: active,
            stock: trackStock ? stockHalves / 2 : -1,
            perDose: perDose,
            courseDays: courseDays
        })
        if (error.length > 0) {
            errorLabel.text = error
            return
        }
        done()
    }

    header: ToolBar {
        Material.background: Theme.foil
        Material.elevation: 0
        RowLayout {
            anchors.fill: parent
            ToolButton {
                text: "رجوع"
                Material.foreground: Theme.pharmacy
                onClicked: editor.done()
            }
            Label {
                Layout.fillWidth: true
                text: editor.isNew ? "دوا جديد" : "تعديل الدوا"
                font.pixelSize: Theme.textName
                font.weight: Font.Bold
                color: Theme.ink
            }
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: form.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: form
            x: Theme.gap
            y: 8
            width: parent.width - 2 * Theme.gap
            spacing: 12

            TextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: "اسم الدوا"
                font.pixelSize: Theme.textName
            }
            TextField {
                id: dosageField
                Layout.fillWidth: true
                placeholderText: "الجرعة، مثلاً: قرص واحد"
            }
            TextField {
                id: notesField
                Layout.fillWidth: true
                placeholderText: "ملاحظة، مثلاً: بعد الأكل"
            }

            // Times
            Label {
                text: "المواعيد"
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 10
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "هيرن قبل كل ميعاد بـ" + App.beforeMinutes + " دقايق، وبعده بـ"
                      + App.afterMinutes + " دقايق لو مدستش «أخدته»."
                font.pixelSize: Theme.textSmall
                color: Theme.muted
            }
            Flow {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: editor.times
                    Rectangle {
                        id: chip
                        required property string modelData
                        width: chipRow.implicitWidth + 12
                        height: Theme.px(44)
                        radius: height / 2
                        color: Theme.pharmacySoft

                        RowLayout {
                            id: chipRow
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.leftMargin: 16
                            spacing: 2
                            Label {
                                text: App.formatTime(chip.modelData)
                                font.pixelSize: Theme.textBody
                                font.weight: Font.DemiBold
                                color: Theme.pharmacy
                            }
                            ToolButton {
                                contentItem: Glyph {
                                    name: "close"
                                    size: Theme.px(14)
                                    color: Theme.pharmacy
                                }
                                implicitWidth: Theme.px(36)
                                implicitHeight: Theme.px(36)
                                onClicked: editor.removeTime(chip.modelData)
                                Accessible.name: "شيل الميعاد"
                            }
                        }
                    }
                }

                Button {
                    text: "+ ضيف ميعاد"
                    flat: true
                    Material.foreground: Theme.pharmacy
                    onClicked: timePicker.open()
                }
            }

            // Days
            Label {
                text: "الأيام"
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 10
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: "كل يوم"
                    color: Theme.ink
                }
                Switch {
                    checked: editor.days === 0x7F
                    onToggled: editor.days = checked ? 0x7F : 0
                }
            }
            Flow {
                visible: editor.days !== 0x7F
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: App.weekDays
                    Button {
                        required property var modelData
                        readonly property bool on: (editor.days & (1 << (modelData.day - 1))) !== 0
                        text: modelData.short
                        checkable: true
                        checked: on
                        highlighted: on
                        flat: !on
                        Material.background: on ? Theme.pharmacy : Theme.surface
                        onClicked: editor.toggleDay(modelData.day)
                    }
                }
            }

            // Course length
            Label {
                text: "مدة العلاج"
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 10
            }
            ChoiceRow {
                Layout.fillWidth: true
                options: [
                    { text: "على طول", value: 0 },
                    { text: "لمدة محددة", value: 1 }
                ]
                current: editor.courseDays > 0 ? 1 : 0
                onChosen: value => editor.courseDays = value ? 7 : 0
            }
            RowLayout {
                visible: editor.courseDays > 0
                Layout.fillWidth: true
                spacing: 10
                Label {
                    text: "عدد الأيام"
                    color: Theme.ink
                }
                SpinBox {
                    from: 1
                    to: 365
                    editable: true
                    value: Math.max(1, editor.courseDays)
                    onValueModified: editor.courseDays = value
                }
            }
            Label {
                visible: editor.courseDays > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: App.courseEndText(editor.courseDays, editor.startIso)
                      + ". بعدها المنبهات هتقف لوحدها."
                font.pixelSize: Theme.textSmall
                color: Theme.muted
            }

            // Pill box
            Label {
                text: "العلبة"
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 10
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "تابع عدد الحبوب اللي فاضلة"
                    color: Theme.ink
                }
                Switch {
                    checked: editor.trackStock
                    onToggled: editor.trackStock = checked
                }
            }
            ColumnLayout {
                visible: editor.trackStock
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Label {
                        Layout.fillWidth: true
                        text: "فاضل في العلبة"
                        color: Theme.ink
                    }
                    SpinBox {
                        from: 0
                        to: 1998
                        stepSize: 2   // whole pills; halves come from half-pill doses
                        editable: true
                        value: editor.stockHalves
                        onValueModified: editor.stockHalves = value
                        textFromValue: (v, locale) => v % 2 === 0 ? String(v / 2) : (v / 2).toFixed(1)
                        valueFromText: (text, locale) => Math.max(0, Math.round(parseFloat(text) * 2) || 0)
                        inputMethodHints: Qt.ImhFormattedNumbersOnly
                    }
                }
                Label {
                    text: "كل جرعة"
                    color: Theme.ink
                }
                ChoiceRow {
                    Layout.fillWidth: true
                    options: [
                        { text: "نص", value: 0.5 },
                        { text: "1", value: 1 },
                        { text: "2", value: 2 },
                        { text: "3", value: 3 }
                    ]
                    current: editor.perDose
                    onChosen: value => editor.perDose = value
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: "العدد بيقل لوحده مع كل «أخدته»، وهنفكّرك تشتري علبة جديدة لما تبقى تكفّي 3 أيام. لما تشتري، عدّل الرقم هنا."
                    font.pixelSize: Theme.textSmall
                    color: Theme.muted
                }
            }

            Label {
                id: errorLabel
                Layout.fillWidth: true
                visible: text.length > 0
                wrapMode: Text.Wrap
                color: Theme.missed
                font.weight: Font.DemiBold
            }

            Button {
                Layout.fillWidth: true
                Layout.topMargin: 8
                text: "حفظ"
                highlighted: true
                font.pixelSize: Theme.textName
                onClicked: editor.save()
            }

            Button {
                visible: !editor.isNew
                Layout.fillWidth: true
                text: "مسح الدوا"
                flat: true
                Material.foreground: Theme.missed
                onClicked: confirmDelete.open()
            }
        }
    }

    TimePickerDialog {
        id: timePicker
        onPicked: hhmm => editor.addTime(hhmm)
    }

    Dialog {
        id: confirmDelete
        anchors.centerIn: parent
        modal: true
        width: Math.min(340, editor.width - 32)
        title: "تمسح " + nameField.text + "؟"
        Label {
            width: confirmDelete.availableWidth
            wrapMode: Text.Wrap
            text: "هتتمسح كل مواعيده ومنبهاته."
        }
        footer: DialogButtonBox {
            Button {
                text: "امسح"
                flat: true
                Material.foreground: Theme.missed
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: "إلغاء"
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
        onAccepted: {
            App.deleteMedication(editor.medId)
            editor.done()
        }
    }
}
