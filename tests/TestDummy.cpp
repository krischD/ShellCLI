// tests/TestDummy.cpp
#include <gtest/gtest.h>

// TEST(Dummy, AlwaysPass) — Google Test 宏，定义测试用例。
// Dummy = 测试套件名，AlwaysPass = 测试名，CTest 中显示为 Dummy.AlwaysPass
TEST(Dummy, AlwaysPass)
{
    // EXPECT_EQ(1, 1) — 断言 1 == 1。
    // EXPECT_* 失败不中止当前测试（vs ASSERT_* 失败立即返回）
    EXPECT_EQ(1, 1);
}
// 作用: 验证Google Test的头文件路径、链接、运行时都正常工作