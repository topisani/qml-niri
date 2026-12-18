import Niri 0.1
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    visible: true
    width: 700
    height: 500
    title: "Niri Outputs Test"

    Niri {
        id: niri
        Component.onCompleted: connect()
        onErrorOccurred: function(error) { statusText.text = "Error: " + error }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10

        Text {
            id: statusText
            text: "Focused output: " + niri.focusedOutputName
                  + " | virtual outputs supported: " + niri.virtualOutputsSupported
            font.bold: true
        }

        RowLayout {
            Button {
                text: "Create virtual output"
                enabled: niri.virtualOutputsSupported
                onClicked: console.warn("Created", niri.createVirtualOutput("", 1280, 720, 60))
            }
            Button {
                text: "Refresh"
                onClicked: niri.refreshOutputs()
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8
            model: niri.outputs

            delegate: Rectangle {
                id: delegate
                required property Output output
                required property string name
                required property bool isFocused
                required property bool isVirtual

                width: ListView.view.width
                height: column.implicitHeight + 10
                color: isFocused ? "#E3F2FD" : "#F5F5F5"
                border.color: "#CCC"

                // Each workspace on this output
                WorkspaceFilterModel {
                    id: workspaces
                    sourceModel: niri.workspaces
                    output: delegate.name
                }

                Column {
                    id: column
                    x: 5; y: 5
                    Text {
                        font.bold: true
                        text: delegate.name + " - " + delegate.output.make + " " + delegate.output.modelName
                              + (delegate.isVirtual ? " (virtual)" : "")
                    }
                    Text {
                        readonly property var mode: delegate.output.modes[delegate.output.currentMode]
                        text: (mode ? mode.width + "x" + mode.height + "@" + (mode.refreshRate / 1000) + "Hz" : "off")
                              + " | logical " + delegate.output.logicalX + "," + delegate.output.logicalY
                              + " " + delegate.output.logicalWidth + "x" + delegate.output.logicalHeight
                              + " | scale " + delegate.output.outputScale
                              + " | " + delegate.output.outputTransform
                    }
                    Text {
                        text: workspaces.count + " workspaces | active window: "
                              + (delegate.output.activeWindow?.title ?? "none")
                    }
                    Row {
                        spacing: 4
                        Button { text: "Focus"; onClicked: niri.focusMonitor(delegate.name) }
                        Button { text: "Scale 1"; onClicked: niri.setOutputScale(delegate.name, 1) }
                        Button { text: "Scale 2"; onClicked: niri.setOutputScale(delegate.name, 2) }
                        Button {
                            text: "Remove"
                            visible: delegate.isVirtual
                            onClicked: niri.removeVirtualOutput(delegate.name)
                        }
                    }
                }
            }
        }
    }
}
