# tests/CMakeLists.txt

# TestDummy — 目标名, 生成 TestDummy.exe
# TestDummy.cpp — 源码。CMake 会在当前目录(tests/)下找它
# add_executable 是最基本的 CMake 目标定义命令, 这里是纯 C++ 可执行文件，无 QML
add_executable(TestDummy TestDummy.cpp)

# GTest::gtest_main — Google Test 提供的 imported target，包含：
# 1. gtest 库(TEST() 宏、EXPECT_EQ 等断言、测试运行器骨架)
# 2. gtest_main 库(提供一个 main() 函数，自动解析 --gtest_filter 等参数)
# PRIVATE — 测试库无需传播给链接此可执行文件的其他目标(也不会有)
target_link_libraries(TestDummy PRIVATE GTest::gtest_main)

# 应用编译器警告
set_project_warnings(TestDummy)

# 加载 CMake 内置模块 GoogleTest, 提供 gtest_discover_tests() 命令。
# 此模块是 CMake 官方提供的 Google Test 桥接层。
include(GoogleTest)
# 这是这 5 行里最关键的一行。它的工作方式:
# 1. 编译阶段:正常编译 TestDummy.exe
# 2. 编译后(POST_BUILD): CMake 自动运行 TestDummy.exe --gtest_list_tests，解析输出获取所有测试用例名称列表
# 3. 将每个测试用例注册为独立的 CTest test：
#    运行ctest时实际等价于: TestDummy.Dummy.AlwaysPass
#    相比手动add_test(NAME Dummy.alwaysPass COMMAND TestDummy
#     --gtest_filter=Dummy.AlwaysPass), gtest_discover_tests的好处：
#     1. 新增测试用例不用改CMakelists.txt
#     2. 测试名自动同步
#     3. 支持CTest的--parallel、--rerun-failed、--output-on-failure等特性
#     4. 失败时自动打印测试输出
gtest_discover_tests(TestDummy)

# TestCircularBuffer — 环形缓冲区单元测试
add_executable(TestCircularBuffer
    TestCircularBuffer.cpp
    ${CMAKE_SOURCE_DIR}/app/src/IO/CircularBuffer.h   # 列入头文件，使 IDE 可见
)
# ${CMAKE_SOURCE_DIR}/app/src 加到 include path，让 #include "IO/CircularBuffer.h" 能匹配
target_include_directories(TestCircularBuffer PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(TestCircularBuffer PRIVATE
    Qt6::Core           # QByteArray
    GTest::gtest_main   # Google Test 框架 + main()
)
set_project_warnings(TestCircularBuffer)
gtest_discover_tests(TestCircularBuffer)

# TestEndDelimiterDetector — 分隔符帧检测单元测试
add_executable(TestEndDelimiterDetector
    TestEndDelimiterDetector.cpp
    ${CMAKE_SOURCE_DIR}/app/src/Data/EndDelimiterDetector.cpp
)
target_include_directories(TestEndDelimiterDetector PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_link_libraries(TestEndDelimiterDetector PRIVATE
    Qt6::Core           # QByteArray
    GTest::gtest_main   # Google Test 框架 + main()
)
set_project_warnings(TestEndDelimiterDetector)
gtest_discover_tests(TestEndDelimiterDetector)
