import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width:  420
    height: 720
    title: "KRemote"

    // Step sizes matched by index with stepCombo
    readonly property var stepValues: [1, 10, 100, 1000, 10000, 100000]

    Material.theme: Material.Dark
    Material.accent: Material.Green

    background: Rectangle { color: "#111318" }

    // -----------------------------------------------------------------------
    // Header bar
    // -----------------------------------------------------------------------
    header: ToolBar {
        height: 48
        background: Rectangle { color: "#1c1e26" }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin:  12
            anchors.rightMargin: 12

            Label {
                text: "KRemote"
                color: "#e0e0e0"
                font.pixelSize: 18
                font.bold: true
            }
            Item { Layout.fillWidth: true }

            // Connection LED
            Rectangle {
                width: 10; height: 10; radius: 5
                color: wfviewClient.connected ? "#00e676" : "#ef5350"
                Behavior on color { ColorAnimation { duration: 300 } }
            }
            Label {
                text: wfviewClient.connected ? "Online" : "Offline"
                color: wfviewClient.connected ? "#00e676" : "#ef5350"
                font.pixelSize: 12
                leftPadding: 4
            }
        }
    }

    // -----------------------------------------------------------------------
    // Main content
    // -----------------------------------------------------------------------
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        // ── Connection ──────────────────────────────────────────────────
        GroupBox {
            Layout.fillWidth: true
            label: Label { text: "Servidor"; color: "#90caf9"; font.pixelSize: 12 }

            background: Rectangle {
                color: "#1c1e26"; radius: 8
                border.color: "#2a2d3a"; border.width: 1
            }

            RowLayout {
                anchors.fill: parent
                spacing: 8

                TextField {
                    id: ipField
                    placeholderText: "IP del servidor"
                    text: "192.168.1.1"
                    color: "white"
                    font.pixelSize: 15
                    Layout.fillWidth: true
                    enabled: !wfviewClient.connected
                    background: Rectangle {
                        color: "#22263a"; radius: 4
                        border.color: ipField.activeFocus ? "#42a5f5" : "#3a3d50"
                    }
                    leftPadding: 8
                }

                TextField {
                    id: portField
                    text: "50001"
                    color: "white"
                    font.pixelSize: 15
                    implicitWidth: 72
                    enabled: !wfviewClient.connected
                    background: Rectangle {
                        color: "#22263a"; radius: 4
                        border.color: portField.activeFocus ? "#42a5f5" : "#3a3d50"
                    }
                    leftPadding: 8
                    validator: IntValidator { bottom: 1; top: 65535 }
                }

                Button {
                    id: connectBtn
                    text: wfviewClient.connected ? "Desconectar" : "Conectar"
                    implicitWidth: 108
                    background: Rectangle {
                        radius: 5
                        color: wfviewClient.connected
                               ? (connectBtn.pressed ? "#b71c1c" : "#c62828")
                               : (connectBtn.pressed ? "#0d47a1" : "#1565c0")
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "white"
                        font.bold: true
                        font.pixelSize: 13
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment:   Text.AlignVCenter
                    }
                    onClicked: {
                        if (wfviewClient.connected)
                            wfviewClient.disconnectFromServer()
                        else
                            wfviewClient.connectToServer(ipField.text,
                                                         parseInt(portField.text))
                    }
                }
            }
        }

        // ── Frequency display ────────────────────────────────────────────
        Rectangle {
            Layout.fillWidth: true
            height: 112
            color: "#07100a"
            radius: 10
            border.color: wfviewClient.connected ? "#1b4d1b" : "#1a1a1a"
            border.width: 2

            // Scanline overlay
            Repeater {
                model: 14
                Rectangle {
                    x: 0
                    y: index * 8
                    width: parent.width
                    height: 1
                    color: "#08150a"
                }
            }

            Text {
                anchors.centerIn: parent
                text: wfviewClient.frequencyText
                color: wfviewClient.connected ? "#00ff41" : "#1a5c22"
                font.family: "Monospace"
                font.pixelSize: 44
                font.weight: Font.Bold
                font.letterSpacing: 1

                Behavior on color { ColorAnimation { duration: 400 } }
            }

            Label {
                anchors.bottom: parent.bottom
                anchors.right:  parent.right
                anchors.margins: 8
                text: "MHz"
                color: wfviewClient.connected ? "#00aa2a" : "#1a4a1a"
                font.pixelSize: 12
            }
        }

        // ── Band selector + step size ────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Label { text: "Banda:"; color: "#90a4ae"; font.pixelSize: 13 }

            ComboBox {
                id: bandCombo
                Layout.fillWidth: true
                model: ["160m","80m","60m","40m","30m","20m","17m","15m","12m","10m","6m","2m","70cm"]
                currentIndex: 5  // 20m
                onActivated: wfviewClient.setBand(currentText)

                background: Rectangle { color: "#22263a"; radius: 4; border.color: "#3a3d50" }
                contentItem: Text {
                    leftPadding: 8
                    text: bandCombo.displayText
                    color: "white"
                    font.pixelSize: 14
                    verticalAlignment: Text.AlignVCenter
                }
                popup.background: Rectangle { color: "#22263a"; border.color: "#555"; radius: 4 }
                delegate: ItemDelegate {
                    contentItem: Text { text: modelData; color: "white"; font.pixelSize: 14 }
                    background: Rectangle { color: hovered ? "#2e3250" : "transparent" }
                }
            }

            Label { text: "Paso:"; color: "#90a4ae"; font.pixelSize: 13 }

            ComboBox {
                id: stepCombo
                implicitWidth: 96
                model: ["1 Hz","10 Hz","100 Hz","1 kHz","10 kHz","100 kHz"]
                currentIndex: 3  // 1 kHz

                background: Rectangle { color: "#22263a"; radius: 4; border.color: "#3a3d50" }
                contentItem: Text {
                    leftPadding: 6
                    text: stepCombo.displayText
                    color: "white"
                    font.pixelSize: 12
                    verticalAlignment: Text.AlignVCenter
                }
                popup.background: Rectangle { color: "#22263a"; border.color: "#555"; radius: 4 }
                delegate: ItemDelegate {
                    contentItem: Text { text: modelData; color: "white"; font.pixelSize: 12 }
                    background: Rectangle { color: hovered ? "#2e3250" : "transparent" }
                }
            }
        }

        // ── Frequency step buttons ───────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Button {
                text: "▼  −"
                Layout.fillWidth: true
                implicitHeight: 54
                enabled: wfviewClient.connected

                background: Rectangle {
                    radius: 6
                    color: parent.pressed ? "#1a2a3a" : "#141c28"
                    border.color: parent.enabled ? "#1e3a5f" : "#222"
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.enabled ? "#42a5f5" : "#444"
                    font.pixelSize: 22
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment:   Text.AlignVCenter
                }
                onClicked: wfviewClient.stepDown(root.stepValues[stepCombo.currentIndex])
            }

            Button {
                text: "+  ▲"
                Layout.fillWidth: true
                implicitHeight: 54
                enabled: wfviewClient.connected

                background: Rectangle {
                    radius: 6
                    color: parent.pressed ? "#1a2a3a" : "#141c28"
                    border.color: parent.enabled ? "#1e3a5f" : "#222"
                    border.width: 1
                }
                contentItem: Text {
                    text: parent.text
                    color: parent.enabled ? "#42a5f5" : "#444"
                    font.pixelSize: 22
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment:   Text.AlignVCenter
                }
                onClicked: wfviewClient.stepUp(root.stepValues[stepCombo.currentIndex])
            }
        }

        // ── PTT ──────────────────────────────────────────────────────────
        Item {
            Layout.fillWidth: true
            implicitHeight: 110

            Rectangle {
                anchors.fill: parent
                radius: 14
                color: {
                    if (!wfviewClient.connected) return "#1a1a1a"
                    return wfviewClient.ptt ? "#b71c1c" : "#1e1e1e"
                }
                border.color: {
                    if (!wfviewClient.connected) return "#333"
                    return wfviewClient.ptt ? "#ff1744" : "#555"
                }
                border.width: wfviewClient.ptt ? 3 : 1

                Behavior on color       { ColorAnimation { duration: 80 } }
                Behavior on border.color { ColorAnimation { duration: 80 } }

                Column {
                    anchors.centerIn: parent
                    spacing: 6

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "PTT"
                        color: wfviewClient.connected
                               ? (wfviewClient.ptt ? "white" : "#aaa")
                               : "#444"
                        font.pixelSize: 36
                        font.bold: true
                        font.letterSpacing: 6
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: wfviewClient.ptt
                              ? "TRANSMITIENDO"
                              : (wfviewClient.connected ? "Mantener pulsado" : "Sin conexión")
                        color: wfviewClient.ptt ? "#ffcdd2" : "#666"
                        font.pixelSize: 12
                    }
                }

                // Press-and-hold PTT (no toggle — release = TX off)
                MouseArea {
                    anchors.fill: parent
                    enabled: wfviewClient.connected
                    onPressed:   wfviewClient.setPtt(true)
                    onReleased:  wfviewClient.setPtt(false)
                    onCanceled:  wfviewClient.setPtt(false)
                }
            }
        }

        // ── Status bar ───────────────────────────────────────────────────
        Label {
            id: statusLabel
            Layout.fillWidth: true
            Layout.bottomMargin: 4
            horizontalAlignment: Text.AlignHCenter
            text: wfviewClient.connected ? "Conectado a " + ipField.text : "Desconectado"
            color: wfviewClient.connected ? "#69f0ae" : "#ff7043"
            font.pixelSize: 12
        }
    }

    // -----------------------------------------------------------------------
    // Error toast
    // -----------------------------------------------------------------------
    Connections {
        target: wfviewClient
        function onErrorOccurred(msg) {
            statusLabel.text  = msg
            statusLabel.color = "#ff5252"
        }
    }
}
