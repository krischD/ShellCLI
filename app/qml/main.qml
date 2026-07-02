import QtQuick
import QtQuick.Controls
import ShellCLI.Components 1.0

ApplicationWindow {
    id: root
    visible: true
    width: 1024
    height: 680
    title: "Shell CLI"

    readonly property color bg:          "#ffffff"
    readonly property color surface:     "#f0f0f0"
    readonly property color border:      "#d0d0d0"
    readonly property color text:        "#1a1a1a"
    readonly property color subtext:     "#666666"
    readonly property color accent:      "#0066cc"
    readonly property color green:       "#22aa44"
    readonly property color red:         "#dd3333"

    color: bg

    // 记录面板状态
    property string lastBusType: "UART"
    property bool panelWasOpen: false

    function pv(key, defVal) {
        var list = ConnectionViewModel.driverProperties
        for (var i = 0; i < list.length; i++)
            if (list[i].key === key) return list[i].value
        return defVal
    }
    function po(key) {
        var list = ConnectionViewModel.driverProperties
        for (var i = 0; i < list.length; i++)
            if (list[i].key === key) return list[i].options
        return []
    }

    // ── 连接状态变化 ──
    Connections {
        target: ConnectionViewModel
        function onIsConnectedChanged() {
            if (ConnectionViewModel.isConnected) {
                settingsPanel.visible = false
                showToast("连接成功", root.green)
            }
        }
        function onConnectionErrorChanged() {
            if (ConnectionViewModel.connectionError !== "")
                showToast(ConnectionViewModel.connectionError, root.red)
        }
        function onBusTypeChanged() {
            root.lastBusType = ConnectionViewModel.busType
        }
    }

    // ── Toast ──
    function showToast(msg, bgColor) {
        toastText.text = msg
        toastBg.color = bgColor
        toastBg.opacity = 1.0
        toastTimer.restart()
    }

    Rectangle {
        id: toastBg
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top; anchors.topMargin: 42
        width: toastText.width + 32; height: 32; radius: 8
        opacity: 0; z: 100
        Text {
            id: toastText
            anchors.centerIn: parent
            color: "white"; font.pixelSize: 13; font.bold: true
        }
        Behavior on opacity { NumberAnimation { duration: 200 } }
    }
    Timer {
        id: toastTimer
        interval: 2500
        onTriggered: toastBg.opacity = 0
    }

    // ── 顶栏 ──
    Rectangle {
        id: topBar
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        height: 36; color: root.surface; border.color: root.border

        Item {
            anchors.left: parent.left; anchors.leftMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 155; height: 28

            // 磨砂底衬
            Rectangle {
                anchors.fill: parent
                radius: 8; color: "#e8f0fa"; opacity: 0.4
            }

            // 统一 Canvas：柔光 + 渐变 + 玻璃高光
            Canvas {
                anchors.fill: parent
                anchors.leftMargin: 10
                onPaint: {
                    var ctx = getContext("2d")
                    var w = width, h = height
                    ctx.clearRect(0, 0, w, h)
                    ctx.font = "500 17px 'Bahnschrift', 'Segoe UI', sans-serif"
                    ctx.textBaseline = "middle"
                    var textY = h / 2 + 2

                    // 1) 底层柔光阴影
                    ctx.shadowColor = "rgba(70,120,200,0.4)"
                    ctx.shadowBlur = 12
                    ctx.shadowOffsetX = 0
                    ctx.shadowOffsetY = 0
                    ctx.fillStyle = "rgba(70,120,200,0.2)"
                    ctx.fillText("Shell CLI", 0, textY)

                    // 清除 shadow 设置
                    ctx.shadowColor = "transparent"
                    ctx.shadowBlur = 0

                    // 2) 渐变主文字
                    var grad = ctx.createLinearGradient(0, 0, w, 0)
                    grad.addColorStop(0.0, "#3a6098")
                    grad.addColorStop(0.45, "#5580b8")
                    grad.addColorStop(0.75, "#7098cc")
                    grad.addColorStop(1.0, "#8b80c0")
                    ctx.fillStyle = grad
                    ctx.fillText("Shell CLI", 0, textY)

                    // 3) 顶部玻璃反光
                    ctx.save()
                    ctx.beginPath()
                    ctx.rect(0, 0, w, h * 0.45)
                    ctx.clip()
                    ctx.fillStyle = "rgba(255,255,255,0.2)"
                    ctx.fillText("Shell CLI", 0, textY)
                    ctx.restore()
                }
            }
        }
        Rectangle {
            anchors.left: parent.left; anchors.leftMargin: 116
            anchors.verticalCenter: parent.verticalCenter
            width: 8; height: 8; radius: 4
            color: ConnectionViewModel.isConnected ? root.green : root.red
        }
        Rectangle {
            id: gearBtn
            anchors.right: parent.right; anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            width: 30; height: 30; radius: 6
            color: settingsPanel.visible ? root.border : root.surface
            Text {
                anchors.centerIn: parent
                text: "⚙"  // ⚙ gear
                font.pixelSize: 20; color: root.subtext
            }
            MouseArea {
                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                onClicked: settingsPanel.visible = !settingsPanel.visible
            }
        }
    }

    // ── 主区域 ──
    Item {
        id: mainArea
        anchors.left: parent.left; anchors.right: parent.right
        anchors.top: topBar.bottom; anchors.bottom: sendBar.top

        // 终端
        TerminalWidget {
            id: terminal
            anchors.fill: parent
            vt100Enabled: TerminalViewModel.vt100Enabled
            ansiEnabled: TerminalViewModel.ansiEnabled
            terminalMode: TerminalViewModel.terminalMode

            function onDisplayText(text) {
                if (text === "") terminal.clear()
                else terminal.append(text)
            }
            Component.onCompleted: TerminalViewModel.displayText.connect(onDisplayText)
            onDataToSend: function(data) { TerminalViewModel.sendRaw(data) }
        }

        // 点击终端区域 → 关闭设置面板
        MouseArea {
            anchors.fill: parent
            enabled: settingsPanel.visible
            onClicked: settingsPanel.visible = false
        }

        // 设置面板（右侧滑出）
        Rectangle {
            id: settingsPanel
            visible: false
            anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
            width: 280; color: root.bg; border.color: root.border; z: 10

            Flickable {
                id: flick
                anchors.fill: parent; anchors.margins: 14
                contentWidth: parent.width - 28
                contentHeight: settingsCol.height + 20
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: settingsCol
                    width: flick.width
                    spacing: 10

                    // ── 连接/断开 ──
                    Row {
                        spacing: 10
                        Rectangle {
                            width: (settingsCol.width - 10) / 2; height: 32; radius: 8
                            color: ConnectionViewModel.isConnected ? root.surface : root.accent
                            opacity: ConnectionViewModel.isConnected ? 0.4 : 1.0
                            Text {
                                anchors.centerIn: parent
                                text: "连接"; font.pixelSize: 14; font.bold: true
                                color: ConnectionViewModel.isConnected ? root.subtext : "white"
                            }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                enabled: !ConnectionViewModel.isConnected
                                onClicked: ConnectionViewModel.connectDevice()
                            }
                        }
                        Rectangle {
                            width: (settingsCol.width - 10) / 2; height: 32; radius: 8
                            color: ConnectionViewModel.isConnected ? root.red : root.surface
                            opacity: ConnectionViewModel.isConnected ? 1.0 : 0.4
                            Text {
                                anchors.centerIn: parent
                                text: "断开"; font.pixelSize: 14; font.bold: true
                                color: ConnectionViewModel.isConnected ? "white" : root.subtext
                            }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                enabled: ConnectionViewModel.isConnected
                                onClicked: {
                                    ConnectionViewModel.disconnectDevice()
                                    settingsPanel.visible = false
                                }
                            }
                        }
                    }

                    Rectangle { width: parent.width; height: 1; color: root.border }

                    // ── 接口类型 ──
                    Row {
                        spacing: 8
                        Text {
                            text: "接口:"
                            color: root.subtext; font.pixelSize: 12
                            width: 52; anchors.verticalCenter: parent.verticalCenter
                        }
                        ComboBox {
                            id: busTypeBox
                            width: settingsCol.width - 60; height: 30
                            model: ConnectionViewModel.busTypes
                            currentIndex: ConnectionViewModel.busType === "Network" ? 1 : 0
                            onActivated: function(i) { ConnectionViewModel.setBusType(model[i]) }
                        }
                    }

                    // ── UART 配置 ──
                    Column {
                        id: uartSection
                        visible: ConnectionViewModel.busType !== "Network"
                        spacing: 5; width: parent.width

                        Component.onCompleted: {
                            addRow("串口:", "portIndex", 0)
                            addRow("波特率:", "baudRate", 0)
                            addRow("数据位:", "dataBitsIndex", 3)
                            addRow("停止位:", "stopBitsIndex", 0)
                            addRow("校验:", "parityIndex", 0)
                            addRow("流控:", "flowControlIndex", 0)
                        }
                        function addRow(lbl, key, defIdx) {
                            var obj = rowComponent.createObject(uartSection, {"labelText": lbl, "propKey": key, "defIdx": defIdx, "rowWidth": uartSection.width})
                        }
                    }

                    // ── Network 配置 ──
                    Column {
                        id: netSection
                        visible: ConnectionViewModel.busType === "Network"
                        spacing: 5; width: parent.width

                        // TCP/UDP 类型
                        Row {
                            spacing: 8
                            Text { text: "类型:"; color: root.subtext; font.pixelSize: 12; width: 52; anchors.verticalCenter: parent.verticalCenter }
                            ComboBox {
                                width: netSection.width - 60; height: 30
                                model: root.po("socketTypeIndex")
                                currentIndex: root.pv("socketTypeIndex", 0)
                                onActivated: function(i) { ConnectionViewModel.setDriverProperty("socketTypeIndex", i) }
                            }
                        }
                        // 地址
                        Row {
                            spacing: 8
                            Text { text: "地址:"; color: root.subtext; font.pixelSize: 12; width: 52; anchors.verticalCenter: parent.verticalCenter }
                            Rectangle {
                                width: netSection.width - 60; height: 28; radius: 6
                                color: root.surface; border.color: root.border
                                TextInput {
                                    id: addrInput
                                    anchors.fill: parent; anchors.margins: 6
                                    color: root.text; font.pixelSize: 12
                                    verticalAlignment: TextInput.AlignVCenter
                                    Component.onCompleted: text = root.pv("remoteAddress", "127.0.0.1")
                                    onEditingFinished: ConnectionViewModel.setDriverProperty("remoteAddress", text)
                                }
                            }
                        }
                        // TCP 端口
                        Row {
                            spacing: 8
                            Text { text: "TCP端口:"; color: root.subtext; font.pixelSize: 12; width: 52; anchors.verticalCenter: parent.verticalCenter }
                            Rectangle {
                                width: netSection.width - 60; height: 28; radius: 6
                                color: root.surface; border.color: root.border
                                TextInput {
                                    anchors.fill: parent; anchors.margins: 6
                                    color: root.text; font.pixelSize: 12
                                    verticalAlignment: TextInput.AlignVCenter
                                    Component.onCompleted: text = root.pv("tcpPort", "10001")
                                    onEditingFinished: ConnectionViewModel.setDriverProperty("tcpPort", parseInt(text) || 0)
                                }
                            }
                        }
                        // UDP 本地端口
                        Row {
                            spacing: 8
                            Text { text: "UDP本地:"; color: root.subtext; font.pixelSize: 12; width: 52; anchors.verticalCenter: parent.verticalCenter }
                            Rectangle {
                                width: netSection.width - 60; height: 28; radius: 6
                                color: root.surface; border.color: root.border
                                TextInput {
                                    anchors.fill: parent; anchors.margins: 6
                                    text: root.pv("udpLocalPort", "0")
                                    color: root.text; font.pixelSize: 12
                                    verticalAlignment: TextInput.AlignVCenter
                                    onTextChanged: ConnectionViewModel.setDriverProperty("udpLocalPort", parseInt(text) || 0)
                                }
                            }
                        }
                        // UDP 远程端口
                        Row {
                            spacing: 8
                            Text { text: "UDP远程:"; color: root.subtext; font.pixelSize: 12; width: 52; anchors.verticalCenter: parent.verticalCenter }
                            Rectangle {
                                width: netSection.width - 60; height: 28; radius: 6
                                color: root.surface; border.color: root.border
                                TextInput {
                                    anchors.fill: parent; anchors.margins: 6
                                    text: root.pv("udpRemotePort", "8080")
                                    color: root.text; font.pixelSize: 12
                                    verticalAlignment: TextInput.AlignVCenter
                                    onTextChanged: ConnectionViewModel.setDriverProperty("udpRemotePort", parseInt(text) || 0)
                                }
                            }
                        }
                    }

                    Rectangle { width: parent.width; height: 1; color: root.border }

                    // ── 功能选项 ──
                    Grid {
                        columns: 2; spacing: 6; width: parent.width

                        CheckBox { text: "帧解析"; checked: ConnectionViewModel.frameParsingEnabled; onToggled: ConnectionViewModel.setFrameParsing(checked) }
                        CheckBox { text: "时间戳"; checked: TerminalViewModel.showTimestamp; onToggled: TerminalViewModel.setShowTimestamp(checked) }
                        CheckBox { text: "回显"; checked: TerminalViewModel.echo; onToggled: TerminalViewModel.setEcho(checked) }
                        CheckBox { text: "ANSI"; checked: TerminalViewModel.ansiEnabled; onToggled: TerminalViewModel.setAnsiEnabled(checked) }
                        CheckBox { text: "VT-100"; checked: TerminalViewModel.vt100Enabled; onToggled: TerminalViewModel.setVt100Enabled(checked) }
                        CheckBox { text: "终端模式"; checked: TerminalViewModel.terminalMode; onToggled: TerminalViewModel.setTerminalMode(checked) }
                    }
                }
            }
        }
    }

    // ── UART 行组件模板 ──
    Component {
        id: rowComponent
        Row {
            spacing: 8
            property string labelText: ""
            property string propKey: ""
            property int defIdx: 0
            property int rowWidth: 280

            Text {
                text: parent.labelText
                color: root.subtext; font.pixelSize: 12; width: 52
                anchors.verticalCenter: parent.verticalCenter
            }
            ComboBox {
                width: parent.rowWidth - 60; height: 30
                model: root.po(parent.propKey)
                currentIndex: root.pv(parent.propKey, parent.defIdx)
                onActivated: function(i) { ConnectionViewModel.setDriverProperty(parent.propKey, i) }
            }
        }
    }

    // ── 发送栏 ──
    Rectangle {
        id: sendBar
        visible: TerminalViewModel.sendBarVisible
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 38; color: root.surface; border.color: root.border

        Rectangle {
            id: inputBg
            anchors.left: parent.left; anchors.leftMargin: 6
            anchors.right: sendBtn.left; anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            height: 30; color: root.bg; radius: 6; border.color: root.border

            TextInput {
                id: sendInput
                anchors.fill: parent
                anchors.leftMargin: 10; anchors.rightMargin: 10
                verticalAlignment: TextInput.AlignVCenter
                color: root.text; font.pixelSize: 13
                focus: true
                Keys.onReturnPressed: {
                    TerminalViewModel.send(sendInput.text)
                    sendInput.text = ""
                }
            }
            Text {
                visible: sendInput.text === "" && !sendInput.activeFocus
                anchors.left: parent.left; anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: "输入发送内容，Enter 发送..."
                color: "#aaaaaa"; font.pixelSize: 13
            }
        }
        Rectangle {
            id: sendBtn
            anchors.right: parent.right; anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            width: 56; height: 30; radius: 6; color: root.accent
            Text { anchors.centerIn: parent; text: "发送"; color: "white"; font.pixelSize: 13 }
            MouseArea {
                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                onClicked: {
                    TerminalViewModel.send(sendInput.text)
                    sendInput.text = ""
                }
            }
        }
    }
}
