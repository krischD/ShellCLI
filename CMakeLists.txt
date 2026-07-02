# CMakeLists.txt

# 声明CMake的最低版本要求, 隐式的指定CMake的版本为3.20
cmake_minimum_required(VERSION 3.20)
# 声明项目名称、版本和使用的编程语言
# - 项目名称：ShellCLI
# - 项目版本：0.1.0
# - 使用的编程语言：C++(跳过C编译器的检查)
project(ShellCLI VERSION 0.1.0 LANGUAGES CXX)

# 生成 compile_commands.json，供 IDE/编辑器 IntelliSense 使用
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# C++标准设置三部曲
# 1. 要求所有目标使用C++20
set(CMAKE_CXX_STANDARD 20)
# 2. 强制使用指定的C++20, 不允许使用更低版本的C++标准
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# 3. 禁止使用编译器扩展, 确保代码的可移植性和标准兼容性
set(CMAKE_CXX_EXTENSIONS OFF)

# 加载编译器警告函数
# 该函数定义在cmake/CompilerWarnings.cmake文件中, 用于设置编译器的警告选项
# 后续的代码中会调用这个函数来启用特定的编译器警告, 以提高代码质量和安全性
include(cmake/CompilerWarnings.cmake)

# 查找qt6的核心模块, 确保项目能够使用Qt6的核心功能
# REQUIRED表示如果没有找到这些模块, CMake会报错并停止配置过程
# COMPONENTS指定了需要的Qt模块, 包括Core、Qml、Quick、QuickControls2、
# SerialPort和Network, 这些模块提供了不同的功能, 如核心功能、QML支持、快速开发控件、串口通信和网络功能
find_package(Qt6 REQUIRED COMPONENTS
    Core Gui Qml Quick QuickControls2 QuickLayouts SerialPort Network
)

# 显式声明 Qt6.8+ QML 策略
# Qt6.8 改了 QML 资源默认前缀，从 qrc:/ModuleURI/ 变成 qrc:/qt/qml/ModuleURI/。要显式声明接受新前缀。
qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

# GOOGLE_TEST是一个流行的C++测试框架, 用于编写和运行单元测试
# 这里使用FetchContent模块来下载和集成Google Test库
# GOOGLE TEST via FetchContent
# 加载CMake的FetchContent模块, 提供再configure阶段下载外部依赖的能力
include(FetchContent)
FetchContent_Declare(
    # 声明一个名为googletest的外部项目, 指定其Git仓库地址和要使用的标签版本
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
)
FetchContent_MakeAvailable(googletest)
# 实际执行下载 + CMake configure + build集成
# 1.首次执行: git clone googletest -> 下载到build/_deps/googletest-src/
# 2.对下载的源码执行add_subdirectory(), 处理google Test自己的CMakeLists.txt文件
# 3.Goolge Test的CMake文件定义GTest::gtest_main等target, 供后续测试代码使用
# 4.这些target对所有后续target_link_libraries(... Gtest::gtest_main)直接可用

# 子目录分发
# 启用Ctest测试系统, 等价于在构建目录创建CTestTestfile.cmake文件
enable_testing()
# 跳入test目录和app目录, 处理它们各自的CMakeLists.txt文件
add_subdirectory(tests)
add_subdirectory(app)