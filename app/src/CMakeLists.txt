# app/src/CMakeLists.txt

# 开启 Qt 元对象编译——处理 Q_OBJECT、信号槽等 Qt 扩展语法
set(CMAKE_AUTOMOC ON)

# qt_add_executable 定义可执行目标，直接生成 .exe
qt_add_executable(ShellCLIApp
    main.cpp
)

# QML 模块注册：与 qt_add_qml_module 等效，但不绑定到单个 target 的构建类型（exe vs dll）
qt_add_qml_module(ShellCLIApp
    URI "ShellCLI"
    VERSION 1.0
    # QML + 资源统一走 app.qrc，不用 QML_FILES，绕开 qmlcachegen 路径问题
    RESOURCES
        ../rcc/app.qrc
)

# 链接 Qt6 模块，均为顶层 find_package 创建的 imported target
# PRIVATE 表示链接库只对 ShellCLIApp 可见，不传播给依赖它的其他目标
target_link_libraries(ShellCLIApp PRIVATE
    Qt6::Core             # 事件循环、QObject、QString、信号槽等基础设施
    Qt6::Qml              # QML 引擎和 JavaScript 运行时
    Qt6::Quick            # Qt Quick 场景图渲染
    Qt6::QuickControls2   # Button、TextField、ComboBox 等预定义 QML 控件
    Qt6::SerialPort       # QSerialPort、QSerialPortInfo 串口通信
    Qt6::Network          # QTcpSocket、QUdpSocket 网络通信
)

# 启用严格编译器警告（定义在 cmake/CompilerWarnings.cmake）
set_project_warnings(ShellCLIApp)

# WIN32_EXECUTABLE FALSE：Windows 下保留控制台窗口，qDebug 输出可见
set_target_properties(ShellCLIApp PROPERTIES WIN32_EXECUTABLE FALSE)
