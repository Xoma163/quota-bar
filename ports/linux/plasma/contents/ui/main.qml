import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Support

PlasmoidItem {
    id: root
    property var state: ({label: "Quota: —", stale: true})
    property bool busy: false
    readonly property bool ru: state.russian !== undefined ? state.russian : Qt.locale().name.startsWith("ru")
    preferredRepresentation: compactRepresentation
    toolTipMainText: "QuotaBar"
    toolTipSubText: root.state.tooltip || ""
    function run(command) {
        if (busy) return
        busy = true
        source.connectSource("codex-quota-bar " + command)
    }
    Support.DataSource {
        id: source
        engine: "executable"
        connectedSources: []
        onNewData: function(name, data) {
            disconnectSource(name)
            root.busy = false
            try { root.state = JSON.parse(data.stdout) } catch (_) { root.state = {label: "Quota: —", stale: true} }
        }
    }
    Timer { interval: 30000; repeat: true; running: true; triggeredOnStart: true; onTriggered: root.run("panel-status") }
    Support.DataSource {
        id: preferences
        engine: "executable"
        connectedSources: []
        onNewData: function(name, data) { disconnectSource(name); root.run("panel-status") }
    }
    compactRepresentation: Controls.ToolButton {
        text: root.state.label
        display: Controls.AbstractButton.TextBesideIcon
        icon.source: root.state.icon === false ? "" : Qt.resolvedUrl("../images/quotabar.svg")
        icon.color: "transparent"
        icon.width: 16
        icon.height: 16
        opacity: root.state.stale ? 0.55 : 1
        Layout.minimumWidth: implicitWidth
        onClicked: root.expanded = !root.expanded
    }
    fullRepresentation: ColumnLayout {
        Layout.minimumWidth: 240
        Layout.minimumHeight: implicitHeight
        Controls.Label { text: root.state.accountLabel || ""; enabled: false; textFormat: Text.PlainText }
        Controls.Label { text: root.state.status || "QuotaBar" }
        Controls.Button { text: root.ru ? "Обновить сейчас" : "Refresh now"; enabled: !root.busy; onClicked: root.run("refresh") }
        Controls.MenuSeparator { visible: !!root.state.signedIn; Layout.fillWidth: true }
        Controls.Label { visible: !!root.state.signedIn; enabled: false; text: root.state.providerHeading || "" }
        Controls.Label { visible: root.state.credits >= 0; enabled: false; text: (root.ru ? "Доступно сбросов: " : "Available resets: ") + root.state.credits }
        Repeater {
            model: root.state.credits > 0 && Array.isArray(root.state.creditDetails) ? root.state.creditDetails : []
            delegate: Controls.Label {
                required property string modelData
                Layout.leftMargin: 12
                text: modelData
                textFormat: Text.PlainText
                enabled: false
            }
        }
        Controls.Button { text: root.ru ? "Открыть Usage" : "Open Usage"; visible: !!root.state.signedIn; onClicked: Qt.openUrlExternally(root.state.usageUrl) }
        Controls.MenuSeparator { visible: !!root.state.signedIn; Layout.fillWidth: true }
        Controls.Button { text: root.ru ? "Настройки…" : "Settings…"; onClicked: preferences.connectSource("codex-quota-bar settings") }
    }
}
