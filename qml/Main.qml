import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: window

    width: 420
    height: 860
    visible: true
    title: "دوايا"
    color: Theme.foil

    LayoutMirroring.enabled: true
    LayoutMirroring.childrenInherit: true

    Material.theme: Theme.dark ? Material.Dark : Material.Light
    Material.primary: Theme.pharmacy
    Material.accent: Theme.pharmacy
    Material.background: Theme.foil
    Material.foreground: Theme.ink

    font.family: Theme.fontFamily
    font.pixelSize: Theme.textBody

    // Called from main.cpp (--shots) and from the pages.
    function showTab(index) {
        tabs.currentIndex = index
    }

    function openEditor(medId) {
        stack.push(editorComponent, { medId: medId ? medId : "" })
    }

    // --shots helper: 0 = تلقائي, 1 = صباحي, 2 = مسائي
    function setLook(mode, textScale) {
        Theme.setMode(mode)
        Theme.setTextScale(textScale)
    }

    function scrollEditorToEnd() {
        if (stack.depth > 1)
            stack.currentItem.scrollToEnd()
    }

    function openImport(text) {
        stack.push(importComponent, { initialText: text ? text : "" })
    }

    // A list that came in through its link (or "Share -> دوايا"): add it right away.
    // If it's broken, the import page explains what's wrong.
    function addSharedList(text) {
        const result = App.addSharedListNow(text)
        if (result.error.length > 0) {
            openImport(text)
            return
        }
        while (stack.depth > 1)
            stack.pop(null, StackView.Immediate)
        showTab(2)
        listAddedDialog.show(result.added, result.skipped)
    }

    function toast(message) {
        errorBar.text = message
        errorBar.open()
        toastTimer.restart()
    }

    // --shots helper
    function openShare() {
        shareDialog.open()
    }
    function closeShareForShots() {
        shareDialog.close()
    }
    function closeDialogsForShots() {
        listAddedDialog.close()
    }

    function closeEditor() {
        if (stack.depth > 1)
            stack.pop(null, StackView.Immediate)
    }

    StackView {
        id: stack
        anchors.fill: parent

        initialItem: Item {
            StackLayout {
                id: pages
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: tabs.top
                currentIndex: tabs.currentIndex

                TodayPage {
                    onAddRequested: window.openEditor("")
                }
                CalendarPage {}
                MedicationsPage {
                    onEditRequested: medId => window.openEditor(medId)
                    onShareRequested: shareDialog.open()
                    onImportRequested: window.openImport("")
                }
                SettingsPage {}
            }

            TabBar {
                id: tabs
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                Material.background: Theme.surface
                font.pixelSize: Math.min(18, Theme.px(15)) // four tabs must fit at the biggest text size

                TabButton { text: "النهارده" }
                TabButton { text: "التقويم" }
                TabButton { text: "أدويتي" }
                TabButton { text: "الإعدادات" }
            }
        }
    }

    Component {
        id: importComponent
        ImportPage {
            onDone: added => {
                stack.pop()
                if (added > 0) {
                    window.showTab(2)
                    window.toast(added === 1 ? "اتضاف دوا واحد ومنبهاته." : "اتضافت " + added + " أدوية ومنبهاتها.")
                }
            }
        }
    }

    ShareDialog {
        id: shareDialog
        onCopied: window.toast("اتنسخت القايمة. الصقها في واتساب أو أي مكان.")
    }

    Timer {
        id: toastTimer
        interval: 3500
        onTriggered: errorBar.close()
    }

    Component.onCompleted: {
        const shared = App.takeIncomingShare()
        if (shared.length > 0)
            addSharedList(shared)
    }

    Component {
        id: editorComponent
        MedicationEditor {
            onDone: stack.pop()
        }
    }

    // Android: back button closes the editor first.
    onClosing: close => {
        if (stack.depth > 1) {
            close.accepted = false
            stack.pop()
        }
    }

    AlarmDialog {
        id: alarmDialog
    }

    ListAddedDialog {
        id: listAddedDialog
    }

    Connections {
        target: App
        function onAlarmRaised(title, body, doseKey) {
            alarmDialog.show(title, body, doseKey)
        }
        function onStorageError(message) {
            window.toast(message)
        }
        function onSharedListReceived() {
            const shared = App.takeIncomingShare()
            if (shared.length > 0)
                window.addSharedList(shared)
        }
    }

    Popup {
        id: errorBar
        property alias text: errorLabel.text
        x: Theme.gap
        y: window.height - height - 80
        width: window.width - 2 * Theme.gap
        padding: 14
        background: Rectangle { radius: 10; color: Theme.ink }
        Label {
            id: errorLabel
            width: parent.width
            wrapMode: Text.Wrap
            color: Theme.foil
        }
    }
}
