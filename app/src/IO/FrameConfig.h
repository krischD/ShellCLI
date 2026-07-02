// app/src/IO/FrameConfig.h
#pragma once

#include <QByteArray>
#include <QString>

enum class FrameDetectionMode {
    EndDelimiter,       // 分隔符模式
    StartEndDelimiter,  // 起止标记模式 (预留)
    FixedLength         // 定长模式 (预留)
};

struct FrameConfig {
    bool enabled = false;
    FrameDetectionMode mode = FrameDetectionMode::EndDelimiter;
    QByteArray endMarker{"\n"};
    QByteArray startMarker;      // StartEndDelimiter 模式用
    qsizetype fixedLength = 0;   // FixedLength 模式用
};
