import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes

ApplicationWindow {
    id: root
    width: 940
    height: 620
    minimumWidth: 720
    minimumHeight: 500
    visible: backend.settingsVisible
    title: Qt.application.displayName || "Диктуй"
    color: theme.background
    font.family: theme.fontFamily
    font.pixelSize: theme.textSize + 2
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.background

    readonly property color foreground: theme.foreground
    readonly property color accent: theme.accent
    readonly property color dim: theme.colors.light_foreground || mix(foreground, 0.72)
    readonly property color line: mix(foreground, 0.16)
    readonly property color surface: theme.colors.lighter_background || mix(foreground, 0.06)
    readonly property color sidebar: theme.colors.dark_background || mix(foreground, 0.035)
    readonly property color errorColor: theme.colors.red
    readonly property bool compact: width < 850
    readonly property bool recording: backend.state === "recording"
    readonly property bool busy: backend.state === "transcribing"
    readonly property int base: theme.textSize
    readonly property int corner: Math.min(12, theme.radius)
    readonly property int gap: compact ? 18 : 30
    property bool onboarding: backend.firstRun
    property string page: "general"
    property bool returnToSetup: false
    Component.onCompleted: if (onboarding) page = "setup"
    Connections {
        target: backend
        function onPreferencesChanged() {
            if (root.onboarding && backend.preferences.includes("finish")) {
                root.onboarding = false
                root.page = "general"
            }
        }
    }
    property bool details: false
    readonly property var pages: [
        { id: "general", name: "Диктовка", icon: "mic" },
        { id: "keys", name: "Клавиши", icon: "keys" },
        { id: "indicator", name: "Индикатор", icon: "wave" },
        { id: "setup", name: "Система", icon: "tune" },
        { id: "model", name: "Распознавание", icon: "chip" },
        { id: "about", name: "О программе", icon: "info" }
    ]
    function mix(color, opacity) {
        return Qt.tint(theme.background, Qt.rgba(color.r, color.g, color.b, opacity))
    }
    readonly property bool systemKeys: backend.preferences.includes("system")
    function keyLabel(chord) {
        if (chord === "Alt_R") return "Правый Alt"
        return chord.replace("mouse:274", "Колёсико").replace("mouse:275", "Мышь 4")
            .replace("mouse:276", "Мышь 5").replace("SPACE", "Пробел")
            .replace("CTRL", "Ctrl").replace("SHIFT", "Shift").replace("ALT", "Alt").replace("SUPER", "Super")
    }
    function microphoneName(name) {
        for (var i = 0; i < backend.microphones.length; ++i)
            if (backend.microphones[i].name === name) return backend.microphones[i].description
        return name || "Системный микрофон"
    }
    function microphoneAvailable(name) {
        if (name === "") return true
        for (var i = 0; i < backend.microphones.length; ++i)
            if (backend.microphones[i].name === name) return true
        return false
    }
    onPageChanged: {
        if (page !== "keys") returnToSetup = false
        editor.listen("")
        scroll.contentY = 0
    }
    onClosing: close => {
        close.accepted = false
        backend.hideSettings()
    }
    onVisibleChanged: {
        if (visible) { raise(); requestActivate() }
        else editor.listen("")
    }
    onActiveChanged: if (!active && editor.listening) editor.listen("")
    Shortcut {
        sequence: "Escape"
        enabled: !editor.listening
        onActivated: backend.hideSettings()
    }

    component Symbol: Item {
        id: glyph
        required property string icon
        property color ink: root.foreground
        implicitWidth: 20
        implicitHeight: 20
        Shape {
            width: 24; height: 24
            transform: Scale { xScale: glyph.width / 24; yScale: glyph.height / 24 }
            ShapePath {
                strokeColor: glyph.ink
                fillColor: "transparent"
                strokeWidth: 1.8
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg {
                    path: ({
                        tune: "M3 7h4 M13 7h8 M3 17h8 M17 17h4 M7 7a3 3 0 1 0 6 0a3 3 0 1 0-6 0 M11 17a3 3 0 1 0 6 0a3 3 0 1 0-6 0",
                        mic: "M9 5a3 3 0 0 1 6 0v7a3 3 0 0 1-6 0z M5 11v1a7 7 0 0 0 14 0v-1 M12 19v3 M9 22h6",
                        keys: "M2 5h20v14H2z M5 9h.4 M9.5 9h.4 M14 9h.4 M18.5 9h.4 M5 12h.4 M9.5 12h.4 M14 12h.4 M18.5 12h.4 M8 15.5h8",
                        chip: "M5 5h14v14H5z M9 9h6v6H9z M9 2v3 M15 2v3 M9 19v3 M15 19v3 M2 9h3 M2 15h3 M19 9h3 M19 15h3",
                        info: "M22 12a10 10 0 1 1-20 0a10 10 0 1 1 20 0 M12 11v6 M12 7v.5",
                        clear: "M6 6l12 12 M18 6L6 18",
                        copy: "M8 8h13v13H8z M15 4V3H3v12h1",
                        check: "M4 13l5 5L20 6",
                        download: "M12 2v13 M6 9l6 6 6-6 M3 16v5h18v-5",
                        stop: "M5 5h14v14H5z",
                        arrow: "M5 12h14 M13 6l6 6-6 6",
                        refresh: "M3 12a9 9 0 0 1 9-9 9.75 9.75 0 0 1 6.74 2.74L21 8 M21 3v5h-5 M21 12a9 9 0 0 1-9 9 9.75 9.75 0 0 1-6.74-2.74L3 16 M8 16H3v5",
                        wave: "M2 10v4 M6 6v12 M10 2v20 M14 7v10 M18 4v16 M22 10v4"
                    })[glyph.icon] || ""
                }
            }
        }
    }

    component Caption: Label {
        color: root.dim
        font.pixelSize: root.base
        font.letterSpacing: 0.4
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }
    component Body: Label {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        color: root.foreground
        wrapMode: Text.Wrap
        lineHeight: 1.15
    }
    component Divider: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: root.line
    }
    component ActionButton: Button {
        id: action
        property string symbol: ""
        property bool plain: false
        implicitHeight: Math.max(38, label.implicitHeight + 18)
        implicitWidth: caption.implicitWidth + (plain ? 18 : 28)
        topInset: 0; bottomInset: 0
        padding: 0
        opacity: enabled ? 1 : 0.45
        font.pixelSize: root.base + 1
        background: Rectangle {
            radius: root.corner
            color: action.highlighted ? root.accent : action.hovered ? root.mix(root.foreground, 0.1)
                   : action.plain ? "transparent" : root.surface
            opacity: action.down ? 0.72 : 1
            border.color: action.visualFocus ? root.foreground : action.highlighted || action.plain ? "transparent" : root.line
        }
        contentItem: Item {
            Row {
                id: caption
                anchors.centerIn: parent
                spacing: label.visible ? 8 : 0
                Symbol {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 17; height: 17
                    visible: !!action.symbol
                    icon: action.symbol
                    ink: label.color
                }
                Label {
                    id: label
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !!action.text
                    text: action.text
                    color: action.highlighted ? theme.accentForeground : root.foreground
                    font.pixelSize: action.font.pixelSize
                    font.bold: action.highlighted
                }
            }
        }
    }
    component RefreshButton: Button {
        id: refreshButton
        objectName: "refreshButton"
        implicitWidth: 38
        implicitHeight: 38
        topInset: 0; bottomInset: 0; leftInset: 0; rightInset: 0
        topPadding: 0; bottomPadding: 0; leftPadding: 0; rightPadding: 0
        padding: 0
        opacity: enabled ? 1 : 0.45
        Accessible.name: "Обновить список микрофонов"
        ToolTip.visible: refreshButton.hovered
        ToolTip.text: "Обновить список микрофонов"
        background: Rectangle {
            radius: root.corner
            color: refreshButton.hovered ? root.mix(root.foreground, 0.1) : root.surface
            opacity: refreshButton.down ? 0.72 : 1
            border.color: refreshButton.visualFocus ? root.foreground : root.line
        }
        property bool spinning: false
        function startSpin() {
            if (refreshButton.spinning)
                return
            settle.stop()
            refreshButton.spinning = true
            refreshGlyph.rotation = refreshGlyph.rotation % 360
            spin.from = refreshGlyph.rotation
            spin.to = refreshGlyph.rotation + 360
            spin.restart()
        }
        function stopSpin() {
            if (!refreshButton.spinning)
                return
            refreshButton.spinning = false
            spin.stop()
            const angle = refreshGlyph.rotation
            const target = Math.round(angle / 180) * 180
            const distance = Math.abs(target - angle)
            if (distance < 0.5) {
                settle.stop()
                refreshGlyph.rotation = 0
                return
            }
            settle.from = angle
            settle.to = target
            settle.duration = Math.max(40, Math.round(distance / (360 / 850)))
            settle.restart()
        }
        Connections {
            target: backend
            function onMicrophonesRefreshingChanged() {
                if (backend.microphonesRefreshing) refreshButton.startSpin()
                else refreshButton.stopSpin()
            }
        }
        Component.onCompleted: if (backend.microphonesRefreshing) startSpin()
        contentItem: Item {
            Symbol {
                id: refreshGlyph
                objectName: "refreshGlyph"
                anchors.centerIn: parent
                width: 18
                height: 18
                icon: "refresh"
                ink: root.foreground
                transformOrigin: Item.Center
                NumberAnimation {
                    id: spin
                    target: refreshGlyph
                    property: "rotation"
                    duration: 850
                    loops: Animation.Infinite
                    easing.type: Easing.Linear
                    running: false
                }
                NumberAnimation {
                    id: settle
                    target: refreshGlyph
                    property: "rotation"
                    easing.type: Easing.InOutSine
                    onFinished: {
                        if (!refreshButton.spinning)
                            refreshGlyph.rotation = refreshGlyph.rotation % 180
                    }
                }
            }
        }
    }
    component Card: Rectangle {
        id: card
        default property alias content: body.data
        property string title
        Layout.fillWidth: true
        implicitHeight: body.implicitHeight + 36
        radius: root.corner
        color: root.mix(root.foreground, 0.03)
        border.color: root.line
        ColumnLayout {
            id: body
            anchors.fill: parent
            anchors.margins: 18
            spacing: 14
            Caption { visible: !!card.title; text: card.title }
        }
    }
    component Keycap: Rectangle {
        id: cap
        required property string value
        property bool selected: false
        implicitWidth: Math.max(36, capText.implicitWidth + 18)
        implicitHeight: capText.implicitHeight + 15
        color: selected ? root.mix(root.accent, 0.10) : root.surface
        radius: Math.min(4, root.corner)
        border.color: selected ? root.mix(root.accent, 0.65) : root.mix(root.foreground, 0.36)
        Rectangle {
            anchors { bottom: parent.bottom; left: parent.left; right: parent.right; margins: 1 }
            height: 2
            color: cap.border.color
            opacity: 0.6
        }
        Label {
            id: capText
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -1
            text: cap.value
            color: cap.selected ? root.accent : root.foreground
            font.pixelSize: root.base + 1
            font.bold: true
        }
    }
    component Preference: Button {
        id: pref
        required property string option
        required property string hint
        readonly property bool on: backend.preferences.includes(option)
        objectName: option
        enabled: !backend.pending && !root.recording
        Accessible.role: Accessible.CheckBox
        Accessible.checked: on
        Accessible.description: hint
        Layout.fillWidth: true
        implicitHeight: Math.max(62, words.implicitHeight + 20)
        topInset: 0; bottomInset: 0
        leftPadding: 8; rightPadding: 8; verticalPadding: 0
        onClicked: backend.configure(option, !on)
        background: Rectangle {
            radius: root.corner
            color: pref.hovered || pref.visualFocus ? root.surface : "transparent"
            border.color: pref.visualFocus ? root.accent : "transparent"
        }
        contentItem: RowLayout {
            spacing: 16
            ColumnLayout {
                id: words
                Layout.fillWidth: true
                spacing: 4
                Body { text: pref.text; font.bold: true }
                Caption { text: pref.hint }
            }
            Rectangle {
                implicitWidth: 40; implicitHeight: 22
                radius: 11
                color: pref.on ? root.accent : root.mix(root.foreground, 0.19)
                opacity: backend.pending === pref.option ? 0.5 : 1
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    x: pref.on ? 21 : 3
                    width: 16; height: 16; radius: 8
                    color: pref.on ? theme.accentForeground : root.foreground
                    Behavior on x { NumberAnimation { duration: 120 } }
                }
            }
        }
    }

    component MicChoice: Button {
        id: choice
        required property var entry
        property bool selected: false
        text: entry.description
        objectName: "microphone:" + entry.name
        Accessible.role: Accessible.RadioButton
        Accessible.checked: selected
        Accessible.name: text
        Layout.fillWidth: true
        implicitHeight: Math.max(44, choiceLabel.implicitHeight + 16)
        topInset: 0; bottomInset: 0
        padding: 0
        leftPadding: 12; rightPadding: 12
        background: Rectangle {
            radius: root.corner
            color: choice.selected ? root.mix(root.accent, 0.10)
                   : choice.hovered || choice.visualFocus ? root.surface : "transparent"
            border.color: choice.selected ? root.mix(root.accent, 0.55)
                          : choice.visualFocus ? root.accent : root.line
        }
        contentItem: RowLayout {
            spacing: 10
            Label {
                id: choiceLabel
                Layout.fillWidth: true
                text: choice.text
                color: choice.selected ? root.accent : root.foreground
                font.pixelSize: root.base + 1
                font.bold: choice.selected
                wrapMode: Text.Wrap
            }
            Symbol {
                visible: choice.selected
                icon: "check"
                ink: root.accent
                Layout.preferredWidth: 18
                Layout.preferredHeight: 18
            }
        }
    }

    component ModelDownload: Card {
        visible: !backend.modelReady
        title: "ПЕРВЫЙ ЗАПУСК"
        Body { text: "Скачайте модель " + backend.engineLabel + ". После этого вы сможете диктовать без интернета."; font.pixelSize: root.base + 4 }
        ProgressBar { Layout.fillWidth: true; visible: backend.downloadProgress >= 0; value: backend.downloadProgress / 100 }
        Body { visible: !!backend.downloadError; color: root.errorColor; text: backend.downloadError }
        ActionButton {
            text: backend.downloadProgress >= 0 ? "Загрузка · " + backend.downloadProgress + " %" : "Скачать модель · " + backend.modelSizeLabel
            symbol: "download"
            highlighted: true
            enabled: backend.downloadProgress < 0
            onClicked: backend.downloadModel()
        }
    }
    component NavItem: Button {
        id: nav
        required property var entry
        property bool current: root.page === entry.id
        text: entry.name
        Layout.fillWidth: true
        implicitHeight: Math.max(42, navText.implicitHeight + 10)
        padding: 0
        topInset: 0; bottomInset: 0
        leftPadding: 0; rightPadding: 0
        onClicked: root.page = entry.id
        background: Rectangle {
            color: nav.current ? root.mix(root.accent, 0.12) : nav.hovered ? root.surface : "transparent"
            radius: root.corner
            border.color: nav.visualFocus ? root.accent : "transparent"
            Rectangle {
                height: 20; width: 3
                anchors.verticalCenter: parent.verticalCenter
                color: root.accent
                visible: nav.current
            }
        }
        contentItem: RowLayout {
            spacing: 11
            Symbol { Layout.leftMargin: 12; icon: nav.entry.icon; ink: navText.color }
            Label {
                id: navText
                Layout.fillWidth: true
                color: nav.current ? root.accent : root.foreground
                font.bold: nav.current
                font.pixelSize: root.base + (root.compact ? 1 : 2)
                text: nav.text
                wrapMode: Text.Wrap
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            Layout.preferredWidth: root.compact ? 184 : 212
            Layout.fillHeight: true
            color: root.sidebar
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 4
                RowLayout {
                    Layout.leftMargin: 12
                    Layout.topMargin: 14
                    Layout.bottomMargin: 34
                    spacing: 12
                    Symbol { icon: "wave"; ink: root.accent; implicitWidth: 31; implicitHeight: 31 }
                    Column {
                        spacing: 2
                        Label { text: "Диктуй"; font.pixelSize: root.base + 10; font.bold: true }
                        Label { visible: Qt.application.name === "diktui-testing"; text: "БЕТА"; color: root.accent; font.letterSpacing: 2; font.pixelSize: 10 }
                    }
                }
                Repeater {
                    model: root.pages
                    NavItem { required property var modelData; entry: modelData }
                }
                Item { Layout.fillHeight: true }
                Divider {}
                ColumnLayout {
                    Layout.margins: 12
                    spacing: 6
                    Caption { text: "Версия " + Qt.application.version }
                    ActionButton {
                        Layout.fillWidth: true
                        text: "Выход"
                        onClicked: backend.quit()
                    }
                }
            }
        }
        Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: root.line }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: root.gap
            spacing: 22
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    font.pixelSize: root.base + 12
                    font.bold: true
                    text: root.page === "setup" && root.onboarding ? "С чего начать" : root.pages.find(p => p.id === root.page).name
                }
                Rectangle { implicitWidth: 8; implicitHeight: 8; radius: 4; color: status.color }
                Label {
                    id: status
                    TapHandler { enabled: backend.state === "error"; onTapped: root.page = "general" }
                    ToolTip.visible: statusHover.hovered && !!backend.errorText
                    ToolTip.text: backend.errorText
                    HoverHandler { id: statusHover }
                    color: backend.state === "error" ? root.errorColor : !backend.modelReady ? root.dim : root.accent
                    font.pixelSize: root.base + 1
                    text: backend.state === "error" ? "Ошибка диктовки ↗" : !backend.modelReady ?
                          (backend.downloadProgress >= 0 ? "Загрузка" : "Нужна модель")
                          : root.recording ? "Запись" : root.busy ? "Распознавание" : "Готов"
                }
            }
            Flickable {
                id: scroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: pagesColumn.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { width: 5 }
                ColumnLayout {
                    id: pagesColumn
                    width: parent.width
                    spacing: 16
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: root.page === "general"
                        spacing: 18
                        Card {
                            visible: !!backend.errorText
                            Body { text: backend.errorText; color: root.errorColor }
                            Body { text: backend.errorDetails; visible: root.details; font.pixelSize: root.base }
                            RowLayout {
                                ActionButton { text: "Сбросить ошибку"; onClicked: backend.clearError() }
                                ActionButton { text: root.details ? "Скрыть" : "Подробнее"; onClicked: root.details = !root.details }
                            }
                        }
                        ModelDownload {}
                        Card {
                            id: microphoneCard
                            title: "МИКРОФОН"
                            property bool failed: false
                            function choose(name) {
                                failed = !backend.setInputDevice(name)
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3
                                    Body {
                                        text: root.microphoneName(backend.inputDevice)
                                        font.bold: true
                                        font.pixelSize: root.base + 1
                                    }
                                    Caption {
                                        visible: backend.inputDevice !== "" && !root.microphoneAvailable(backend.inputDevice)
                                        text: "Выбранный микрофон сейчас не найден в системе."
                                        color: root.errorColor
                                    }
                                }
                                RefreshButton {
                                    enabled: !root.recording && !root.busy
                                    onClicked: backend.refreshMicrophones()
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                visible: backend.microphones.length > 1
                                Repeater {
                                    model: backend.microphones
                                    MicChoice {
                                        required property var modelData
                                        entry: modelData
                                        selected: backend.inputDevice === modelData.name
                                        enabled: !root.recording && !root.busy
                                        onClicked: microphoneCard.choose(modelData.name)
                                    }
                                }
                            }
                            Caption {
                                visible: !!backend.microphoneError
                                text: backend.microphoneError
                                color: root.errorColor
                            }
                            Caption {
                                visible: microphoneCard.failed
                                text: "Не удалось сохранить выбор. Проверьте config.json."
                                color: root.errorColor
                            }
                            Caption {
                                text: root.recording || root.busy ? "Выбор недоступен во время записи и распознавания."
                                    : "Системный микрофон следует за настройкой PipeWire."
                            }
                        }
                        Card {
                            visible: backend.modelReady
                            border.color: root.mix(root.accent, 0.38)
                            color: root.mix(root.accent, 0.045)
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 18
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Label { text: "Пробная запись"; font.bold: true; font.pixelSize: root.base + 4 }
                                    Body {
                                        color: root.dim
                                        font.pixelSize: root.base + 1
                                        text: root.recording ? "Говорите и нажмите «Остановить»." : "Проверьте микрофон. Текст появится ниже."
                                    }
                                }
                                ActionButton {
                                    text: root.recording ? "Остановить" : "Начать запись"
                                    symbol: root.recording ? "stop" : "mic"
                                    highlighted: true
                                    enabled: !root.busy
                                    onClicked: backend.preview()
                                }
                            }
                        }
                        Card {
                            visible: backend.modelReady
                            RowLayout {
                                Caption { text: "ПОСЛЕДНЯЯ ДИКТОВКА" }
                                ActionButton {
                                    text: "Копировать"; symbol: "copy"; plain: true
                                    enabled: !!backend.lastText
                                    onClicked: backend.copyLast()
                                }
                            }
                            ScrollView {
                                Layout.fillWidth: true
                                Layout.preferredHeight: root.compact ? 82 : 125
                                clip: true
                                contentWidth: availableWidth
                                TextEdit {
                                    width: parent.width
                                    text: backend.lastText
                                    textFormat: TextEdit.PlainText
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.Wrap
                                    color: root.foreground
                                    font.pixelSize: root.base + 5
                                    font.family: root.font.family
                                    Body {
                                        visible: !backend.lastText
                                        text: "Здесь появится распознанный текст"
                                        color: root.dim
                                        width: parent.width
                                    }
                                }
                            }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: root.page === "setup"
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            Layout.bottomMargin: 8
                            visible: root.onboarding
                            Symbol { icon: "wave"; ink: root.accent }
                            ColumnLayout {
                                Layout.fillWidth: true
                                Body { text: backend.engineLabel; font.bold: true }
                                Caption { text: backend.modelReady ? "Модель готова к работе" : backend.engineLanguageLabel + " · " + backend.modelSizeLabel + " · работает без сети после загрузки" }
                            }
                            ActionButton {
                                visible: !backend.modelReady
                                symbol: "download"
                                highlighted: true
                                enabled: backend.downloadProgress < 0
                                text: enabled ? "Скачать" : backend.downloadProgress + " %"
                                onClicked: backend.downloadModel()
                            }
                            Symbol { visible: backend.modelReady; icon: "check"; ink: root.accent }
                        }
                        Body { visible: !!backend.downloadError; text: backend.downloadError; color: root.errorColor }
                        Divider { visible: root.onboarding }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            visible: root.onboarding
                            Symbol { icon: "keys"; ink: root.dim }
                            ColumnLayout {
                                Layout.fillWidth: true
                                Body { text: "Клавиши диктовки"; font.bold: true }
                                Caption {
                                    text: shortcuts.connected ? [shortcuts.hold, shortcuts.alternate, shortcuts.toggle].filter(Boolean).map(root.keyLabel).join("  /  ")
                                          : "Удерживайте клавишу или переключайте запись нажатием."
                                }
                            }
                            ActionButton {
                                text: shortcuts.connected ? "Изменить" : "Выбрать"
                                onClicked: { root.returnToSetup = true; root.page = "keys" }
                            }
                        }
                        Caption { text: "OMARCHY"; Layout.topMargin: root.onboarding ? 14 : 0 }
                        Divider {}
                        Preference {
                            option: "startup"
                            text: "Автозапуск"
                            hint: "При входе в систему запускать в трее без окна."
                        }
                        Preference {
                            option: "widget"
                            text: "Виджет на панели"
                            hint: backend.preferences.includes("unavailable") ? "Нет связи с оболочкой Omarchy."
                                 : "Микрофон справа на панели для быстрой записи."
                        }
                        Preference {
                            option: "system"
                            text: "Системная диктовка"
                            hint: on ? "Alt + пробел запускает Диктуй. Отключите для возврата к прежней диктовке."
                                  : "Заменить текущую диктовку Omarchy для Alt + пробел и правого Alt."
                        }
                        Divider { visible: root.onboarding || !!backend.setupError }
                        Body { visible: !!backend.setupError; text: backend.setupError; color: root.errorColor }
                        RowLayout {
                            Layout.fillWidth: true
                            visible: root.onboarding
                            Caption { text: "Вернуться к настройкам можно в разделе Система." }
                            ActionButton {
                                text: "Готово"
                                enabled: !backend.pending
                                highlighted: backend.modelReady
                                symbol: "arrow"
                                onClicked: backend.configure("finish", true)
                            }
                        }
                    }
                    ColumnLayout {
                        id: editor
                        Layout.fillWidth: true
                        visible: root.page === "keys"
                        spacing: root.compact ? 10 : 18
                        property string hold: shortcuts.hold
                        property string alternate: shortcuts.alternate
                        property string toggle: shortcuts.toggle
                        property string listening: ""
                        property string problem: ""
                        property bool saved: false
                        readonly property bool dirty: hold !== shortcuts.hold || alternate !== shortcuts.alternate || toggle !== shortcuts.toggle
                        function listen(which) {
                            if (listening === which) return
                            problem = ""
                            saved = false
                            listening = which
                            shortcuts.setCapturing(!!which)
                            if (which) forceActiveFocus()
                        }
                        function setKey(which, key) {
                            if (key && ["hold", "alternate", "toggle"].some(k => k !== which && editor[k] === key)) {
                                problem = "Эта клавиша уже назначена."
                                return
                            }
                            if (which === "hold") hold = key
                            else if (which === "alternate") alternate = key
                            else toggle = key
                            listen("")
                            saved = false
                            problem = ""
                        }
                        function accept(key, modifiers, mouse) {
                            const result = shortcuts.capture(key, modifiers, mouse)
                            if (result) setKey(listening, result)
                            else problem = "Попробуйте F1–F24 или Ctrl, Alt, Super с буквой, цифрой или пробелом."
                        }
                        Keys.onPressed: event => {
                            if (!listening) return
                            event.accepted = true
                            if (event.isAutoRepeat) return
                            if (event.key === Qt.Key_Escape) listen("")
                            else if ([Qt.Key_Backspace, Qt.Key_Delete].includes(event.key)) setKey(listening, "")
                            else if (listening !== "toggle" && (event.key === Qt.Key_AltGr ||
                                     (event.key === Qt.Key_Alt && [100, 108].includes(event.nativeScanCode))))
                                setKey(listening, "Alt_R")
                            else if (![Qt.Key_Control, Qt.Key_Shift, Qt.Key_Alt, Qt.Key_Meta].includes(event.key))
                                accept(event.key, event.modifiers, 0)
                        }
                        Body {
                            text: "Выберите поле справа и нажмите клавишу или кнопку мыши."
                            color: root.dim
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.margins: 12
                                Caption { text: "РЕЖИМ ЗАПИСИ" }
                                Caption { Layout.preferredWidth: root.compact ? 176 : 212; Layout.fillWidth: false; text: "НАЗНАЧЕНИЕ" }
                            }
                            Divider {}
                            BindingRow {
                                mode: "hold"
                                name: "Удерживать"
                                en: "Push to Talk"
                                hint: "Удерживайте клавишу, пока говорите."
                                chord: editor.hold
                            }
                            Divider {}
                            BindingRow {
                                mode: "alternate"
                                name: "Вторая клавиша"
                                en: "Push to Talk"
                                hint: "Любая из двух запускает запись."
                                chord: editor.alternate
                            }
                            Divider {}
                            BindingRow {
                                mode: "toggle"
                                name: "Переключение"
                                en: "Toggle"
                                hint: "Нажмите для начала и ещё раз для вставки."
                                chord: editor.toggle
                            }
                            Divider {}
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            visible: !!editor.listening
                            spacing: 10
                            Keycap { value: "Esc" }
                            Caption { text: "Отмена" }
                            Keycap { value: "Backspace" }
                            Caption { text: "Убрать" }
                        }
                        Caption {
                            visible: !editor.listening
                            text: root.systemKeys ? "Omarchy также включает удержание правого Alt и переключение по Alt + пробел."
                                : "Клавиши работают во всех окнах, пока Диктуй запущен."
                        }
                        Body {
                            text: editor.problem || shortcuts.error
                            visible: !!text
                            color: root.errorColor
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Caption {
                                text: editor.saved && !shortcuts.error ? "Сохранено" : ""
                                color: root.accent
                            }
                            ActionButton {
                                text: "Отменить"
                                plain: true
                                visible: editor.dirty
                                onClicked: {
                                    editor.listen("")
                                    editor.hold = shortcuts.hold
                                    editor.alternate = shortcuts.alternate
                                    editor.toggle = shortcuts.toggle
                                    editor.problem = ""
                                }
                            }
                            ActionButton {
                                text: "Применить"
                                symbol: "check"
                                highlighted: true
                                enabled: !root.recording && !editor.listening && (editor.dirty || !!shortcuts.error)
                                onClicked: {
                                    editor.problem = shortcuts.apply(editor.hold, editor.toggle, editor.alternate)
                                    editor.saved = !editor.problem
                                    if (editor.saved && root.returnToSetup) root.page = "setup"
                                }
                            }
                        }
                    }
                    ColumnLayout {
                        id: placement
                        Layout.fillWidth: true
                        visible: root.page === "indicator"
                        spacing: 16
                        property bool failed: false
                        function save(x, y) {
                            failed = !backend.moveIndicator(Math.round(x), Math.round(y))
                        }
                        Body {
                            text: "Перетащите индикатор или нажмите в нужном месте на схеме экрана."
                            color: root.dim
                        }
                        Rectangle {
                            id: screenMap
                            objectName: "screenMap"
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(302, root.height * 0.46, width * 0.56)
                            color: root.sidebar
                            radius: root.corner
                            border.color: pointer.pressed ? root.accent : root.line
                            Repeater {
                                model: 2
                                Rectangle {
                                    required property int index
                                    anchors.centerIn: parent
                                    width: index ? 1 : parent.width - 18
                                    height: index ? parent.height - 18 : 1
                                    color: root.line
                                }
                            }
                            Rectangle {
                                id: marker
                                width: 76; height: 26; radius: 13
                                color: "#10141c"
                                border.color: root.accent
                                x: 10 + (screenMap.width - width - 20) * (pointer.pressed ? pointer.px : backend.indicatorPosition.x) / 1000
                                y: 10 + (screenMap.height - height - 20) * (pointer.pressed ? pointer.py : backend.indicatorPosition.y) / 1000
                                Row {
                                    anchors.centerIn: parent
                                    spacing: 2
                                    Repeater {
                                        model: [3,6,9,5,12,16,7,5,11,8,4,7,3]
                                        Rectangle {
                                            required property int modelData
                                            width: 2; height: modelData; radius: 1
                                            anchors.verticalCenter: parent.verticalCenter
                                            color: root.accent
                                        }
                                    }
                                }
                            }
                            MouseArea {
                                id: pointer
                                anchors.fill: parent
                                preventStealing: true
                                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.CrossCursor
                                property real px
                                property real py
                                function axis(v, size, inset) {
                                    const p = 1000 * (v - inset) / (size - 2 * inset)
                                    return Math.abs(p - 500) < 18 ? 500 : Math.max(0, Math.min(1000, p))
                                }
                                function updatePoint(mouse) {
                                    px = axis(mouse.x, width, marker.width / 2 + 10)
                                    py = axis(mouse.y, height, marker.height / 2 + 10)
                                }
                                onPressed: mouse => updatePoint(mouse)
                                onPositionChanged: mouse => { if (pressed) updatePoint(mouse) }
                                onReleased: mouse => {
                                    updatePoint(mouse)
                                    placement.save(px, py)
                                }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            ActionButton {
                                text: "Показать на экране"
                                symbol: "wave"
                                highlighted: true
                                enabled: !root.recording && !root.busy
                                onClicked: backend.previewIndicator()
                            }
                            Item { Layout.fillWidth: true }
                            ActionButton {
                                text: "Вернуть вниз"
                                enabled: backend.indicatorPosition.x !== 500 || backend.indicatorPosition.y !== 1000
                                onClicked: placement.save(500, 1000)
                            }
                        }
                        Caption {
                            text: placement.failed ? "Не удалось сохранить положение. Проверьте config.json."
                                : "Положение сохраняется сразу. Предпросмотр длится 3 секунды и не включает микрофон."
                            color: placement.failed ? root.errorColor : root.dim
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: root.page === "model"
                        spacing: 16
                        ModelDownload {}
                        Card {
                            visible: backend.modelReady
                            title: "РАСПОЗНАВАНИЕ РЕЧИ"
                            Body { text: backend.modelLabel + " · " + backend.engineLanguageLabel + " · " + backend.modelSizeLabel; font.bold: true }
                            Caption { text: "Рантайм: " + backend.engineRuntime + " " + backend.engineVersion }
                            Caption { text: backend.modelPath; wrapMode: Text.WrapAnywhere }
                        }
                        Card {
                            title: "ВЫЧИСЛЕНИЯ"
                            Caption { text: "Где выполнять распознавание речи" }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                ActionButton {
                                    text: "Видеокарта (GPU)"
                                    highlighted: backend.computeMode === "gpu"
                                    enabled: !root.recording && !root.busy
                                    onClicked: backend.setComputeMode("gpu")
                                }
                                ActionButton {
                                    text: "Процессор (CPU)"
                                    highlighted: backend.computeMode === "cpu"
                                    enabled: !root.recording && !root.busy
                                    onClicked: backend.setComputeMode("cpu")
                                }
                            }
                            Body { text: backend.computeSummary; font.bold: true }
                            Caption { visible: !!backend.deviceInfo; text: backend.deviceInfo; wrapMode: Text.WrapAnywhere }
                            RowLayout {
                                ActionButton { text: "Проверить устройства"; onClicked: backend.refreshDevices() }
                                ActionButton { text: "Сбросить движок"; enabled: !root.recording; onClicked: backend.resetEngine() }
                            }
                            Caption {
                                text: backend.computeMode === "gpu" && backend.computeSummary.startsWith("CPU")
                                    ? "Видеокарта сейчас недоступна — распознавание идёт на процессоре."
                                    : backend.computeMode === "gpu"
                                    ? "Вычисления идут на видеокарте через Vulkan. При недоступности GPU Диктуй перейдёт на процессор."
                                    : "Вычисления идут на процессоре. Видеокарта не используется."
                            }
                            Divider { visible: backend.gpuSpeeds.length > 0 || backend.cpuSpeeds.length > 0 }
                            RowLayout {
                                Layout.fillWidth: true
                                visible: backend.gpuSpeeds.length > 0 || backend.cpuSpeeds.length > 0
                                spacing: 10
                                Caption { Layout.fillWidth: false; text: "Видеокарта (GPU)" }
                                Item { Layout.fillWidth: true }
                                Body {
                                    Layout.fillWidth: false
                                    visible: backend.gpuSpeeds.length > 0
                                    text: backend.gpuSpeeds.join(" · ")
                                    font.bold: true
                                }
                                Caption {
                                    Layout.fillWidth: false
                                    visible: backend.gpuSpeeds.length === 0
                                    text: "Пока нет замеров"
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                visible: backend.gpuSpeeds.length > 0 || backend.cpuSpeeds.length > 0
                                spacing: 10
                                Caption { Layout.fillWidth: false; text: "Процессор (CPU)" }
                                Item { Layout.fillWidth: true }
                                Body {
                                    Layout.fillWidth: false
                                    visible: backend.cpuSpeeds.length > 0
                                    text: backend.cpuSpeeds.join(" · ")
                                    font.bold: true
                                }
                                Caption {
                                    Layout.fillWidth: false
                                    visible: backend.cpuSpeeds.length === 0
                                    text: "Пока нет замеров"
                                }
                            }
                            Caption {
                                visible: backend.gpuSpeeds.length > 0 || backend.cpuSpeeds.length > 0
                                text: "Скорость — во сколько раз быстрее реального времени. Показаны последние 3 замера для каждого режима."
                            }
                            Caption {
                                visible: backend.gpuSpeeds.length === 0 && backend.cpuSpeeds.length === 0
                                text: "Скорость распознавания появится после первых записей на видеокарте и процессоре."
                            }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: root.page === "about"
                        spacing: 16
                        Card {
                            title: Qt.application.displayName + "  " + Qt.application.version
                            Body { text: "Речь распознаётся локально. После загрузки модели интернет для диктовки не нужен." }
                            Caption { text: "Модель: " + backend.modelLabel }
                            Caption { text: "Рантайм: " + backend.engineRuntime + " " + backend.engineVersion }
                        }
                        Card {
                            title: "МИКРОФОН"
                            Body { text: root.microphoneName(backend.inputDevice) + " · 16 кГц · моно" }
                        }
                        Card {
                            title: "ВСТАВКА ТЕКСТА"
                            Body { text: "При диктовке в других программах Диктуй копирует фразу в буфер обмена и нажимает Ctrl + V. Для терминалов используется Ctrl + Shift + V." }
                            Caption { text: "Если вставка не сработала, вставьте текст вручную. Пробная запись остаётся в приложении." }
                        }
                    }
                }
            }
        }
    }

    component BindingRow: Rectangle {
        id: row
        required property string mode
        required property string name
        required property string en
        required property string hint
        required property string chord
        readonly property bool listening: editor.listening === mode
        Layout.fillWidth: true
        implicitHeight: Math.max(root.compact ? 74 : 82, bindingLayout.implicitHeight + 28)
        color: listening ? root.mix(root.accent, 0.075) : field.hovered ? root.mix(root.foreground, 0.035) : "transparent"
        RowLayout {
            id: bindingLayout
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 7
                Body {
                    text: row.name + " (" + row.en + ")"
                    font.pixelSize: root.base + 3
                    font.bold: true
                    color: row.listening ? root.accent : root.foreground
                }
                Caption { text: row.hint; font.pixelSize: root.base + 1 }
            }
            Button {
                id: field
                objectName: row.mode
                text: row.listening ? "Нажмите…" : row.chord ? root.keyLabel(row.chord) : row.mode === "alternate" ? (root.systemKeys ? "Правый Alt · Omarchy" : "Добавить") : "Назначить"
                Accessible.name: row.name + " " + text
                enabled: !root.recording
                Layout.preferredWidth: root.compact ? 144 : 178
                implicitHeight: Math.max(54, caps.implicitHeight + 16)
                padding: 0
                topInset: 0; bottomInset: 0
                onClicked: editor.listen(row.listening ? "" : row.mode)
                background: Rectangle {
                    color: row.listening ? root.mix(root.accent, 0.13) : root.sidebar
                    radius: root.corner
                    border.color: row.listening || field.hovered || field.visualFocus ? root.accent : root.line
                    border.width: row.listening ? 2 : 1
                }
                contentItem: Item {
                    Grid {
                        id: caps
                        anchors.centerIn: parent
                        columns: Math.min(2, Math.max(1, row.chord.split(" + ").length))
                        scale: Math.min(1, (parent.width - 10) / Math.max(1, implicitWidth))
                        spacing: 5
                        visible: !!row.chord && !row.listening
                        Repeater {
                            model: row.chord ? root.keyLabel(row.chord).split(" + ") : []
                            Keycap { required property string modelData; value: modelData; selected: true }
                        }
                    }
                    Label {
                        anchors.fill: parent
                        anchors.margins: 4
                        visible: !caps.visible
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.Wrap
                        text: field.text
                        color: row.listening ? root.accent : root.dim
                        font.pixelSize: root.base + 1
                    }
                }
            }
            ActionButton {
                symbol: "clear"
                plain: true
                enabled: !!row.chord || row.listening
                opacity: enabled ? 1 : 0.15
                Accessible.name: "Убрать назначение"
                onClicked: editor.setKey(row.mode, "")
            }
        }
    }
    MouseArea {
        anchors.fill: parent
        enabled: !!editor.listening
        acceptedButtons: Qt.MiddleButton | Qt.BackButton | Qt.ForwardButton
        onPressed: mouse => editor.accept(0, mouse.modifiers, mouse.button)
    }
}
