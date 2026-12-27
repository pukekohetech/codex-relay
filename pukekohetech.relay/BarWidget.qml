import QtQuick
import qs.Commons
import qs.Ui

BarWidget {
  id: root
  moduleName: "pukekohetech.relay"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight
  Translations { id: strings; directory: Qt.resolvedUrl("i18n") }
  WidgetButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: "⇄"
    tooltipText: strings.t("hint")
    onPressed: function(mouseButton) {
      if (!root.bar) return
      root.bar.run("omarchy-launch-or-focus ^Codex.Relay.Team$ -- codex-relay")
    }
  }
}
