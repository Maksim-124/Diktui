import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: root

    width: 760
    height: 560
    minimumWidth: 560
    minimumHeight: 420
    visible: backend.settingsVisible
    title: "Диктуй"
    color: "#101012"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    onClosing: function(close) {
        close.accepted = false
        backend.hideSettings()
    }
    onVisibleChanged: if (visible) {
        raise()
        requestActivate()
    }

    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        onActivated: backend.hideSettings()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 14

        RowLayout {
            Layout.fillWidth: true

            Label {
                text: "Диктуй"
                font.pixelSize: 28
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                implicitHeight: 28
                implicitWidth: status.implicitWidth + 20
                radius: Math.min(theme.radius, 14)
                color: backend.state === "recording" ? "#7f1d1d"
                     : backend.state === "transcribing" ? "#1e3a5f"
                     : backend.state === "error" ? "#7f1d1d"
                     : "#1f2937"

                Label {
                    id: status
                    anchors.centerIn: parent
                    text: backend.statusText
                    font.pixelSize: 13
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 88
            radius: theme.radius
            color: "#17171a"
            border.width: 1
            border.color: backend.state === "recording" ? "#ef4444" : "#2a2a2f"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 16

                ColumnLayout {
                    spacing: 2
                    Label {
                        text: "Клавиша"
                        color: "#9ca3af"
                        font.pixelSize: 12
                    }
                    Label {
                        text: backend.shortcutText
                        font.pixelSize: 15
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: backend.state === "recording" ? "Остановить" : "Начать запись"
                    highlighted: backend.state === "recording"
                    onClicked: backend.toggle()
                }
            }
        }

        Label {
            text: "Последняя диктовка"
            color: "#9ca3af"
            font.pixelSize: 12
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: theme.radius
            color: "#17171a"
            border.width: 1
            border.color: "#2a2a2f"
            clip: true

            ScrollView {
                anchors.fill: parent
                anchors.margins: 12

                TextArea {
                    text: backend.lastText
                    readOnly: true
                    wrapMode: TextArea.Wrap
                    color: "#e5e7eb"
                    placeholderText: "Здесь появится распознанный текст"
                    background: null
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: backend.errorText.length > 0
            text: backend.errorText
            color: "#f87171"
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true

            Label {
                text: backend.modelReady ? "GigaAM v4 · модель найдена" : "GigaAM v4 · модель не найдена"
                color: backend.modelReady ? "#9ca3af" : "#f87171"
                font.pixelSize: 12
                ToolTip.visible: modelHover.hovered
                ToolTip.text: backend.modelPath

                HoverHandler { id: modelHover }
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Копировать"
                enabled: backend.lastText.length > 0
                onClicked: backend.copyLast()
            }
        }
    }
}
