import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: row

    property string title
    property string detail
    property bool ok
    property string actionText

    signal actionClicked()

    implicitHeight: content.implicitHeight + 28
    radius: 14
    color: Theme.surface
    border.color: ok ? Theme.line : Theme.due

    RowLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.margins: 16
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: row.title
                font.weight: Font.DemiBold
                color: Theme.ink
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: row.detail
                font.pixelSize: Theme.textSmall
                color: Theme.muted
                wrapMode: Text.Wrap
            }
        }

        Row {
            visible: row.ok
            spacing: 4
            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                name: "check"
                size: Theme.px(18)
                color: Theme.pharmacy
            }
            Label {
                text: "تمام"
                color: Theme.pharmacy
                font.weight: Font.Bold
            }
        }
        Button {
            visible: !row.ok
            text: row.actionText
            highlighted: true
            onClicked: row.actionClicked()
        }
    }
}
