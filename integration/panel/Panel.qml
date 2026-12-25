import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Quickshell
import Quickshell.Io
import Quickshell.Services.SystemTray
import qs.Commons
import qs.Commons as Commons
import qs.Ui

Panel {
  id: root
  moduleName: "diktui.panel"
  ipcTarget: "diktui.panel"
  manageIpc: true

  readonly property color foreground: bar ? bar.foreground : Commons.Color.foreground
  readonly property color dim: Qt.darker(foreground, 1.55)
  readonly property color borderColor: Commons.Color.popups.border
  readonly property string fontFamily: bar ? bar.fontFamily : Style.font.family

  property string lastText: ""
  property string errorText: ""
  property string stateText: "Готов"
  property string engineLabel: "GigaAM v4"

  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight


  readonly property var trayItem: {
    var values = SystemTray.items.values
    for (var i = 0; i < values.length; ++i) {
      if (String(values[i].id) === "diktui") return values[i]
    }
    return null
  }
  readonly property string statusText: trayItem && trayItem.tooltipTitle
    ? String(trayItem.tooltipTitle)
    : "Диктуй"
  readonly property bool recording: statusText.indexOf("Запись") !== -1

  function refresh() {
    if (!statusProcess.running)
      statusProcess.running = true
  }

  function toggleRecording() {
    close()
    if (!toggleProcess.running)
      toggleProcess.running = true
    afterToggle.restart()
  }

  function openSettings() {
    if (!showProcess.running)
      showProcess.running = true
    close()
  }

  function quitDiktui() {
    if (!quitProcess.running)
      quitProcess.running = true
    close()
  }

  onOpenedChanged: if (opened) refresh()

  // Starting from Mouse 5 while the panel is open must hand focus back to the
  // app that will receive the text.
  onRecordingChanged: if (recording && opened) close()


  Process {
    id: statusProcess
    command: ["diktui", "status"]
    stdout: StdioCollector {
      id: statusOutput
      waitForEnd: true
    }
    onExited: function(exitCode) {
      if (exitCode !== 0)
        return
      try {
        var data = JSON.parse(statusOutput.text)
        root.lastText = String(data.text || "")
        root.errorText = String(data.error || "")
        root.stateText = root.errorText.length > 0 ? "Ошибка" : String(data.status || "Готов")
        root.engineLabel = String(data.engineLabel || root.engineLabel)
      } catch (error) {
      }
    }
  }

  Process {
    id: toggleProcess
    command: ["diktui", "toggle"]
  }

  Process {
    id: showProcess
    command: ["diktui", "show"]
  }

  Process {
    id: quitProcess
    command: ["diktui", "quit"]
  }

  Timer {
    id: afterToggle
    interval: 900
    repeat: false
    onTriggered: root.refresh()
  }

  Timer {
    interval: 1000
    repeat: true
    running: root.opened
    onTriggered: root.refresh()
  }

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: "\uf130"
    active: root.recording
    tooltipText: "Диктуй — " + root.stateText

    onPressed: function(buttonCode) {
      if (buttonCode === Qt.RightButton)
        root.openSettings()
      else
        root.toggle()
    }
  }

  KeyboardPanel {
    id: panel
    anchorItem: button
    owner: root
    bar: root.bar
    open: root.opened
    focusTarget: keyCatcher
    contentWidth: panel.fittedContentWidth(Style.space(360))
    contentHeight: panel.fittedContentHeight(column.implicitHeight, Style.space(520))

    PanelKeyCatcher {
      id: keyCatcher
      anchors.fill: parent
      implicitHeight: column.implicitHeight
      onCloseRequested: root.close()

      Flickable {
        id: panelFlick
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        interactive: contentHeight > height
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        Column {
          id: column
          x: Style.space(2)
          width: panelFlick.width - Style.space(4)
          spacing: Style.space(12)

          RowLayout {
            width: parent.width
            spacing: Style.space(10)

            Text {
              text: "\uf130"
              color: root.recording ? Commons.Color.urgent : Commons.Color.accent
              font.family: root.fontFamily
              font.pixelSize: Style.font.heading
              Layout.alignment: Qt.AlignVCenter
            }

            ColumnLayout {
              Layout.fillWidth: true
              spacing: 0

              Text {
                text: "Диктуй"
                color: root.foreground
                font.family: root.fontFamily
                font.pixelSize: Style.font.heading
                font.bold: true
              }
              Text {
                Layout.fillWidth: true
                text: root.stateText
                color: root.dim
                font.family: root.fontFamily
                font.pixelSize: Style.font.bodySmall
                elide: Text.ElideRight
              }
            }
          }

          PanelSeparator { foreground: root.foreground }

          Text {
            width: parent.width
            text: root.lastText.length > 0
              ? root.lastText
              : "Скажи что-нибудь — распознанный текст появится здесь."
            color: root.lastText.length > 0 ? root.foreground : root.dim
            font.family: root.fontFamily
            font.pixelSize: Style.font.body
            wrapMode: Text.Wrap
            maximumLineCount: 5
            elide: Text.ElideRight
            opacity: 0.92
          }

          Text {
            width: parent.width
            visible: root.errorText.length > 0
            text: root.errorText
            color: Commons.Color.urgent
            font.family: root.fontFamily
            font.pixelSize: Style.font.bodySmall
            wrapMode: Text.Wrap
          }

          PanelSeparator { foreground: root.foreground }

          ActionRow {
            label: root.recording ? "Остановить запись" : "Начать запись"
            fill: root.recording ? Commons.Color.urgent : Commons.Color.accent
            textColor: Commons.Color.background
            onClicked: root.toggleRecording()
          }

          ActionRow {
            label: "Настройки"
            outlined: true
            fill: "transparent"
            textColor: root.foreground
            onClicked: root.openSettings()
          }

          Item { width: 1; height: Style.space(2) }

          RowLayout {
            width: parent.width
            Text {
              text: root.engineLabel + " · локально"
              color: root.dim
              font.family: root.fontFamily
              font.pixelSize: Style.font.bodySmall
              Layout.fillWidth: true
            }
            Text {
              text: "Выход"
              color: root.dim
              font.family: root.fontFamily
              font.pixelSize: Style.font.bodySmall
              MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.quitDiktui()
              }
            }
          }
        }
      }
    }
  }

  component ActionRow: Rectangle {
    id: row
    property string label
    property color fill
    property color textColor
    property bool outlined: false
    signal clicked()

    width: parent ? parent.width : 0
    implicitHeight: Style.space(40)
    radius: Style.cornerRadius
    color: row.fill
    border.width: row.outlined ? 1 : 0
    border.color: root.borderColor

    Text {
      anchors.centerIn: parent
      text: row.label
      color: row.textColor
      font.family: root.fontFamily
      font.pixelSize: Style.font.body
    }

    MouseArea {
      anchors.fill: parent
      cursorShape: Qt.PointingHandCursor
      onClicked: row.clicked()
    }
  }
}
