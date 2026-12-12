import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: root

    width: 960
    height: 660
    minimumWidth: 720
    minimumHeight: 500
    visible: backend.settingsVisible
    title: "Диктуй"
    color: "#0f0f11"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property string page: "general"
    property bool showErrorDetails: false
    readonly property var pages: [
        { id: "general", title: "Общие" },
        { id: "keys", title: "Клавиши" },
        { id: "model", title: "Модель" },
        { id: "microphone", title: "Микрофон" },
        { id: "text", title: "Текст" },
        { id: "dictionary", title: "Словарь" },
        { id: "history", title: "История" },
        { id: "about", title: "О программе" }
    ]
    readonly property int cardRadius: Math.max(theme.radius, 10)
    readonly property color surface: "#17171a"
    readonly property color surfaceRaised: "#1d1d21"
    readonly property color line: "#2a2a30"
    readonly property color dim: "#9ca3af"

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

    component Card: Rectangle {
        id: card
        property string title
        default property alias content: body.data
        Layout.fillWidth: true
        implicitHeight: layout.implicitHeight + 36
        radius: root.cardRadius
        color: root.surface
        border.width: 1
        border.color: root.line

        ColumnLayout {
            id: layout
            anchors.fill: parent
            anchors.margins: 18
            spacing: 10

            Label {
                text: card.title
                color: root.dim
                font.pixelSize: 12
                visible: text.length > 0
            }
            ColumnLayout {
                id: body
                Layout.fillWidth: true
                spacing: 10
            }
        }
    }

    component NavItem: Rectangle {
        id: nav
        property string label
        property string pageId
        property bool active: root.page === pageId
        Layout.fillWidth: true
        implicitHeight: 38
        radius: root.cardRadius
        color: hover.hovered && !active ? "#1c1c20" : "transparent"
        Behavior on color { ColorAnimation { duration: 120 } }

        HoverHandler { id: hover }
        TapHandler { onTapped: root.page = nav.pageId }

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: theme.accent
            opacity: nav.active ? 0.14 : 0
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 10

            Rectangle {
                width: 4
                height: 16
                radius: 2
                color: nav.active ? theme.accent : "transparent"
            }
            Label {
                text: nav.label
                color: nav.active ? theme.accent : "#e5e7eb"
                font.pixelSize: 14
                Layout.fillWidth: true
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.preferredWidth: 220
            Layout.fillHeight: true
            color: "#141416"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        width: 34
                        height: 34
                        radius: 10
                        color: theme.accent
                        Label {
                            anchors.centerIn: parent
                            text: "Д"
                            color: theme.accentForeground
                            font.pixelSize: 18
                            font.bold: true
                        }
                    }
                    ColumnLayout {
                        spacing: 0
                        Label { text: "Диктуй"; font.pixelSize: 18; font.bold: true }
                        Label { text: "локальная диктовка"; color: root.dim; font.pixelSize: 11 }
                    }
                }

                Item { Layout.preferredHeight: 12 }

                Repeater {
                    model: root.pages
                    delegate: NavItem {
                        required property var modelData
                        label: modelData.title
                        pageId: modelData.id
                    }
                }

                Item { Layout.fillHeight: true }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 54
                    radius: root.cardRadius
                    color: root.surface
                    border.width: 1
                    border.color: root.line

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 2
                        Label { text: "GigaAM v4"; color: theme.accent; font.pixelSize: 12; font.bold: true }
                        Label {
                            text: backend.computeSummary
                            color: root.dim
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }

        Item { Layout.fillWidth: true }

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            color: root.line
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 480
            anchors.margins: 0
            spacing: 16

            Item { Layout.preferredHeight: 22 }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28

                Label {
                    text: {
                        for (var i = 0; i < root.pages.length; ++i)
                            if (root.pages[i].id === root.page) return root.pages[i].title
                        return ""
                    }
                    font.pixelSize: 24
                    font.bold: true
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    implicitHeight: 28
                    implicitWidth: statusLabel.implicitWidth + 20
                    radius: 14
                    color: backend.state === "recording" ? "#7f1d1d"
                         : backend.state === "transcribing" ? "#1e3a5f"
                         : backend.state === "error" ? "#7f1d1d"
                         : "#1f2937"
                    Label {
                        id: statusLabel
                        anchors.centerIn: parent
                        text: backend.statusText
                        font.pixelSize: 12
                    }
                }
            }

            Flickable {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                contentWidth: width
                contentHeight: pageColumn.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ColumnLayout {
                    id: pageColumn
                    width: parent.width
                    spacing: 14

                    // ---- General -------------------------------------------------
                    ColumnLayout {
                        visible: root.page === "general"
                        Layout.fillWidth: true
                        spacing: 14

                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: backend.errorText.length > 0
                            spacing: 8

                            Label {
                                Layout.fillWidth: true
                                text: backend.errorText
                                color: "#f87171"
                                wrapMode: Text.Wrap
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Button {
                                    text: "Сбросить ошибку"
                                    onClicked: backend.clearError()
                                }
                                Button {
                                    text: "Сбросить движок"
                                    onClicked: {
                                        backend.resetEngine()
                                        root.showErrorDetails = false
                                    }
                                }
                                Item { Layout.fillWidth: true }
                                Button {
                                    text: root.showErrorDetails ? "Скрыть" : "Подробнее"
                                    enabled: backend.errorDetails.length > 0
                                    onClicked: root.showErrorDetails = !root.showErrorDetails
                                }
                            }
                            TextArea {
                                Layout.fillWidth: true
                                Layout.preferredHeight: visible ? 120 : 0
                                visible: root.showErrorDetails && backend.errorDetails.length > 0
                                text: backend.errorDetails
                                readOnly: true
                                wrapMode: TextArea.Wrap
                                color: "#fca5a5"
                                font.pixelSize: 11
                                background: Rectangle {
                                    radius: 8
                                    color: "#1f1414"
                                    border.width: 1
                                    border.color: "#7f1d1d"
                                }
                            }
                        }

                        Card {
                            title: "Диктовка"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14

                                ColumnLayout {
                                    spacing: 3
                                    Label { text: backend.shortcutText; font.pixelSize: 16 }
                                    Label {
                                        text: "Удерживайте — запись, отпустите — текст"
                                        color: root.dim
                                        font.pixelSize: 12
                                    }
                                }
                                Item { Layout.fillWidth: true }
                                Button {
                                    text: backend.state === "recording" ? "Остановить" : "Начать запись"
                                    highlighted: true
                                    onClicked: backend.toggle()
                                }
                            }
                        }

                        Card {
                            title: "Модель"

                            RowLayout {
                                Layout.fillWidth: true
                                ColumnLayout {
                                    spacing: 3
                                    Label {
                                        text: backend.modelReady ? "GigaAM v4 Q8_0" : "Модель не найдена"
                                        color: backend.modelReady ? "#e5e7eb" : "#f87171"
                                        font.pixelSize: 15
                                    }
                                    Label {
                                        text: backend.modelPath
                                        color: root.dim
                                        font.pixelSize: 11
                                        elide: Text.ElideMiddle
                                        Layout.fillWidth: true
                                    }
                                }
                                Item { Layout.fillWidth: true }
                                Label {
                                    text: backend.modelReady ? "готова" : "нет файла"
                                    color: backend.modelReady ? theme.accent : "#f87171"
                                    font.pixelSize: 12
                                }
                            }
                        }

                        Card {
                            title: "Последняя диктовка"

                            TextArea {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 150
                                text: backend.lastText
                                readOnly: true
                                wrapMode: TextArea.Wrap
                                color: "#e5e7eb"
                                placeholderText: "Здесь появится распознанный текст"
                                background: Rectangle {
                                    radius: 8
                                    color: root.surfaceRaised
                                    border.width: 1
                                    border.color: root.line
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "Текст в буфере и вставлен через wtype"
                                    color: root.dim
                                    font.pixelSize: 11
                                    visible: backend.lastText.length > 0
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

                    // ---- Keys ----------------------------------------------------
                    ColumnLayout {
                        visible: root.page === "keys"
                        Layout.fillWidth: true
                        spacing: 14

                        Card {
                            title: "Запись"
                            KeyRow { keys: "Mouse 5 (кнопка 9)"; action: "удерживать — говорить" }
                            KeyRow { keys: "Alt + Space"; action: "начать / остановить" }
                            KeyRow { keys: "Alt + Alt_R"; action: "push-to-talk" }
                            KeyRow { keys: "Escape"; action: "отменить запись" }
                        }
                        Card {
                            title: "Где менять"
                            Label {
                                text: "Клавиша хранится в ~/.config/diktui/hotkeys.lua и подхватывается Hyprland. В следующей версии добавим перехват прямо в этом окне."
                                color: root.dim
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                                font.pixelSize: 12
                            }
                        }
                    }

                    // ---- Model ---------------------------------------------------
                    ColumnLayout {
                        visible: root.page === "model"
                        Layout.fillWidth: true
                        spacing: 14

                        Card {
                            title: "Голосовая модель"
                            Label { text: "GigaAM v4 E2E-RNNT"; font.pixelSize: 16 }
                            Label {
                                text: backend.modelPath
                                color: root.dim
                                wrapMode: Text.WrapAnywhere
                                Layout.fillWidth: true
                                font.pixelSize: 11
                            }
                            Label {
                                text: backend.modelReady ? "Файл найден, 243 МиБ" : "Файл не найден"
                                color: backend.modelReady ? theme.accent : "#f87171"
                                font.pixelSize: 12
                            }
                        }
                        Card {
                            title: "Вычисления"
                            KeyRow { keys: "Движок"; action: backend.computeSummary }
                            KeyRow { keys: "Язык"; action: "русский" }
                            KeyRow { keys: "Сеть"; action: "не используется" }
                            Label {
                                Layout.fillWidth: true
                                visible: backend.deviceInfo.length > 0
                                text: backend.deviceInfo
                                color: root.dim
                                font.pixelSize: 11
                                wrapMode: Text.WrapAnywhere
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Button {
                                    text: "Проверить устройства"
                                    onClicked: backend.refreshDevices()
                                }
                                Button {
                                    text: "Сбросить движок"
                                    enabled: backend.state !== "recording"
                                    onClicked: backend.resetEngine()
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                text: "Если NVIDIA пропала после обновления драйвера, " +
                                      "Диктуй временно считает на CPU. После перезагрузки " +
                                      "проверьте устройства снова."
                                color: root.dim
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                            }
                        }
                    }

                    // ---- Microphone ---------------------------------------------
                    ColumnLayout {
                        visible: root.page === "microphone"
                        Layout.fillWidth: true
                        spacing: 14
                        Card {
                            title: "Вход"
                            Label { text: "Системный микрофон"; font.pixelSize: 16 }
                            Label {
                                text: "Запись идёт в 16 кГц, моно. Выбор устройства появится здесь же."
                                color: root.dim
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                                font.pixelSize: 12
                            }
                        }
                    }

                    // ---- Text ---------------------------------------------------
                    ColumnLayout {
                        visible: root.page === "text"
                        Layout.fillWidth: true
                        spacing: 14
                        Card {
                            title: "Вставка"
                            KeyRow { keys: "Автовставка"; action: "включена" }
                            KeyRow { keys: "Обычные окна"; action: "Ctrl+V" }
                            KeyRow { keys: "Терминалы"; action: "Ctrl+Shift+V (авто)" }
                            Label {
                                text: "Если вставка не удалась, текст остаётся в буфере обмена."
                                color: root.dim
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                                font.pixelSize: 12
                            }
                        }
                    }

                    // ---- Dictionary ---------------------------------------------
                    ColumnLayout {
                        visible: root.page === "dictionary"
                        Layout.fillWidth: true
                        spacing: 14
                        Card {
                            title: "Словарь замен"
                            Label {
                                text: "Пока пусто. Сюда переедет твой словарь терминов и замен."
                                color: root.dim
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                                font.pixelSize: 12
                            }
                        }
                    }

                    // ---- History ------------------------------------------------
                    ColumnLayout {
                        visible: root.page === "history"
                        Layout.fillWidth: true
                        spacing: 14
                        Card {
                            title: "Последняя диктовка"
                            TextArea {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 220
                                text: backend.lastText
                                readOnly: true
                                wrapMode: TextArea.Wrap
                                color: "#e5e7eb"
                                placeholderText: "История пока пуста"
                                background: Rectangle {
                                    radius: 8
                                    color: root.surfaceRaised
                                    border.width: 1
                                    border.color: root.line
                                }
                            }
                        }
                    }

                    // ---- About --------------------------------------------------
                    ColumnLayout {
                        visible: root.page === "about"
                        Layout.fillWidth: true
                        spacing: 14
                        Card {
                            title: "Диктуй"
                            Label { text: "0.1.0"; font.pixelSize: 16 }
                            Label {
                                text: "Локальная диктовка для Omarchy. GigaAM v4, Vulkan, без облака."
                                color: root.dim
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    Item { Layout.preferredHeight: 24 }
                }
            }
        }
    }

    component KeyRow: RowLayout {
        property string keys
        property string action
        Layout.fillWidth: true
        spacing: 12
        Label {
            text: keys
            color: "#e5e7eb"
            font.pixelSize: 13
            Layout.preferredWidth: 190
        }
        Label {
            text: action
            color: root.dim
            font.pixelSize: 13
            Layout.fillWidth: true
        }
    }
}
