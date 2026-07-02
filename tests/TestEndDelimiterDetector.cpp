#include <gtest/gtest.h>
#include "Data/EndDelimiterDetector.h"

TEST(EndDelimiterDetector, SingleNewline)
{
    EndDelimiterDetector detector("\n");
    auto frames = detector.feed("hello\n");
    ASSERT_EQ(frames.size(), 1);
    EXPECT_EQ(frames[0], QByteArray("hello"));
}

TEST(EndDelimiterDetector, MultipleFrames)
{
    EndDelimiterDetector detector("\n");
    auto frames = detector.feed("one\ntwo\nthree\n");
    ASSERT_EQ(frames.size(), 3);
    EXPECT_EQ(frames[0], QByteArray("one"));
    EXPECT_EQ(frames[1], QByteArray("two"));
    EXPECT_EQ(frames[2], QByteArray("three"));
}

TEST(EndDelimiterDetector, PartialFrame)
{
    EndDelimiterDetector detector("\n");
    auto frames1 = detector.feed("hello\nwor");
    ASSERT_EQ(frames1.size(), 1);
    EXPECT_EQ(frames1[0], QByteArray("hello"));

    auto frames2 = detector.feed("ld\n");
    ASSERT_EQ(frames2.size(), 1);
    EXPECT_EQ(frames2[0], QByteArray("world"));
}

TEST(EndDelimiterDetector, CRLF)
{
    EndDelimiterDetector detector("\r\n");
    auto frames = detector.feed("a\r\nb\r\n");
    ASSERT_EQ(frames.size(), 2);
    EXPECT_EQ(frames[0], QByteArray("a"));
    EXPECT_EQ(frames[1], QByteArray("b"));
}

TEST(EndDelimiterDetector, Reset)
{
    EndDelimiterDetector detector("\n");
    detector.feed("incomp");
    detector.reset();
    auto frames = detector.feed("lete\n");
    ASSERT_EQ(frames.size(), 1);
    EXPECT_EQ(frames[0], QByteArray("lete"));
}
