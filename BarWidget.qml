import QtQuick
import qs.Commons
import qs.Ui as Ui

Ui.BarWidget {
  id: root
  moduleName: "pukekohetech.relay"
  implicitWidth: root.vertical ? root.barSize : button.implicitWidth
  implicitHeight: root.vertical ? Math.max(root.barSize, button.implicitHeight) : button.implicitHeight
  Translations { id: strings; directory: Qt.resolvedUrl("i18n") }
  Ui.WidgetButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: "⇄"
    tooltipText: strings.t("hint")
    onPressed: function(mouseButton) {
      const api = root.bar as Ui.PluginBarApi
      if (!api) return
      api.run("omarchy-launch-or-focus ^Codex.Relay.Team$ -- codex-relay")
    }
  }
}
