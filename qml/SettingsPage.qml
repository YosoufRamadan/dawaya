import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page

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

            Label {
                text: "الإعدادات"
                font.pixelSize: Theme.textTitle
                font.weight: Font.Bold
                color: Theme.ink
                Layout.topMargin: 8
            }

            Label {
                text: "الشكل"
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 4
            }
            ChoiceRow {
                Layout.fillWidth: true
                options: [
                    { text: "تلقائي", value: 0 },
                    { text: "صباحي", value: 1 },
                    { text: "مسائي", value: 2 }
                ]
                current: Theme.prefs.mode
                onChosen: value => Theme.setMode(value)
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                visible: Theme.prefs.mode === 0
                text: "التطبيق بيقلب صباحي أو مسائي مع إعداد الموبايل."
                font.pixelSize: Theme.textSmall
                color: Theme.muted
            }

            Label {
                text: "حجم الخط والزراير"
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 10
            }
            ChoiceRow {
                Layout.fillWidth: true
                options: [
                    { text: "عادي", value: 1.0 },
                    { text: "كبير", value: 1.2 },
                    { text: "كبير جداً", value: 1.4 }
                ]
                current: Theme.prefs.textScale
                onChosen: value => Theme.setTextScale(value)
            }

            Label {
                text: "المنبهات"
                font.pixelSize: Theme.textName
                font.weight: Font.DemiBold
                color: Theme.ink
                Layout.topMargin: 10
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "كل ميعاد ليه منبهين: واحد قبله بـ" + App.beforeMinutes
                      + " دقايق، والتاني بعده بـ" + App.afterMinutes
                      + " دقايق. التاني مش بيرن لو دست «أخدته»."
                color: Theme.muted
            }

            // Android permissions
            ColumnLayout {
                visible: App.isMobile
                Layout.fillWidth: true
                spacing: 10

                Label {
                    text: "عشان المنبه يرن في ميعاده"
                    font.pixelSize: Theme.textName
                    font.weight: Font.DemiBold
                    color: Theme.ink
                    Layout.topMargin: 10
                }

                PermissionRow {
                    Layout.fillWidth: true
                    title: "الإشعارات"
                    detail: "من غيرها مش هيظهر ولا يرن أي منبه."
                    ok: App.notificationsAllowed
                    actionText: "اسمح"
                    onActionClicked: App.requestNotificationPermission()
                }
                PermissionRow {
                    visible: App.isAndroid
                    Layout.fillWidth: true
                    title: "المنبهات في ميعادها بالظبط"
                    detail: "لو مقفولة، أندرويد ممكن يأخر المنبه كام دقيقة."
                    ok: App.exactAlarmsAllowed
                    actionText: "افتح الإعدادات"
                    onActionClicked: App.openExactAlarmSettings()
                }
                PermissionRow {
                    visible: App.isAndroid
                    Layout.fillWidth: true
                    title: "توفير البطارية"
                    detail: "في موبايلات زي شاومي وأوبو وريلمي، خلّي التطبيق «بدون قيود» عشان الموبايل ميقفلش المنبهات."
                    ok: App.batteryUnrestricted
                    actionText: "افتح الإعدادات"
                    onActionClicked: App.openBatterySettings()
                }
            }

            Label {
                visible: App.isIos
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "على الآيفون المنبه إشعار بصوت، ومش بيرن لو الموبايل على الصامت. افتح التطبيق مرة في الأسبوع على الأقل عشان يجهّز منبهات الأيام الجاية."
                color: Theme.muted
            }

            Label {
                visible: !App.isMobile
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "نسخة الكمبيوتر بتعرض المنبه جوه التطبيق وهو مفتوح بس. المنبه الحقيقي بيشتغل على الموبايل."
                color: Theme.muted
            }

            Button {
                Layout.fillWidth: true
                Layout.topMargin: 10
                text: "جرّب المنبه (هيرن بعد 10 ثواني)"
                highlighted: true
                onClicked: {
                    App.testAlarm()
                    testNote.visible = true
                }
            }
            Label {
                id: testNote
                visible: false
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: App.isMobile ? "اقفل الشاشة أو اطلع من التطبيق واستنى."
                                   : "استنى 10 ثواني."
                color: Theme.muted
            }
        }
    }
}
