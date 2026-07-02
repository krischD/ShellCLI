#include <gtest/gtest.h>
#include "IO/CircularBuffer.h"

TEST(CircularBuffer, AppendAndReadSingleByte)
{
    CircularBuffer<256> buf;
    uint8_t b = 0x41;
    EXPECT_EQ(buf.append(&b, 1), 1);
    EXPECT_EQ(buf.available(), 1);

    uint8_t out[1];
    EXPECT_EQ(buf.read(out, 1), 1);
    EXPECT_EQ(out[0], 0x41);
    EXPECT_EQ(buf.available(), 0);
}

TEST(CircularBuffer, AppendMultipleReadAll)
{
    CircularBuffer<256> buf;
    uint8_t data[] = {0x01, 0x02, 0x03, 0x04};
    EXPECT_EQ(buf.append(data, 4), 4);
    EXPECT_EQ(buf.available(), 4);

    uint8_t out[4];
    EXPECT_EQ(buf.read(out, 4), 4);
    EXPECT_EQ(out[0], 0x01);
    EXPECT_EQ(out[3], 0x04);
}

TEST(CircularBuffer, WrapAround)
{
    CircularBuffer<8> buf;
    uint8_t data[6] = {1,2,3,4,5,6};
    EXPECT_EQ(buf.append(data, 6), 6);
    uint8_t out[3];
    buf.read(out, 3); // read 3, write head at 0, read head at 3
    EXPECT_EQ(buf.append(data, 3), 3); // wraps
    EXPECT_EQ(buf.available(), 6);
}

TEST(CircularBuffer, OverflowDiscardsOldest)
{
    CircularBuffer<4> buf;
    uint8_t data[] = {10, 20, 30, 40, 50, 60};
    qsizetype written = buf.append(data, 6);
    EXPECT_EQ(written, 6);          // all accepted
    EXPECT_EQ(buf.available(), 4);  // but only 4 kept
    EXPECT_GT(buf.overflowCount(), 0);

    uint8_t out[4];
    buf.read(out, 4);
    EXPECT_EQ(out[0], 30);  // oldest two dropped
    EXPECT_EQ(out[3], 60);
}

TEST(CircularBuffer, KMP_FindPattern)
{
    CircularBuffer<256> buf;
    uint8_t data[] = "hello\nworld\n";
    buf.append(data, 12);

    auto pos = buf.findPatternKMP("\n", 1);
    EXPECT_TRUE(pos.has_value());
    EXPECT_EQ(*pos, 5); // index of first \n
}