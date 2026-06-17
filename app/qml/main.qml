import QtQuick
import QtQuick.Controls

// ApplicationWindow — Qt Quick 顶层窗口控件（自带标题栏、尺寸管理）
ApplicationWindow {
    id: root
    // visible: true — 创建即显示，不加这行窗口不会出现
    visible: true
    width: 1024
    height: 680
    title: "串口调试助手"

    Rectangle {
        // anchors.fill: parent — Rectangle 填充整个窗口
        anchors.fill: parent
        color: "#1e1e2e"    // catppuccin Mocha底色

        Text {
            // anchors.centerIn: parent — Text 居中
            anchors.centerIn: parent
            text: "Hello ShellCLI"
            color: "#cdd6f4"
            font.pixelSize: 24
        }
    }
}