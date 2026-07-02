// app/src/IO/CircularBuffer.h
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>
#include <QByteArray>

template <size_t N>
class CircularBuffer
{
    public:
        // 构造函数
        CircularBuffer() : m_writeIdx(0), m_readIdx(0), m_overflowCount(0), m_size(0) {}

        qsizetype append(const uint8_t* data, qsizetype len)
        {
            for (qsizetype i = 0; i < len; ++i)
            {
                m_buffer[m_writeIdx.load(std::memory_order_relaxed)] = data[i];
                size_t next = (m_writeIdx.load(std::memory_order_relaxed) + 1) % N;
                if (m_size.load(std::memory_order_acquire) >= static_cast<qsizetype>(N))
                {
                    // buffer full: advance read head (drop oldest byte)
                    m_readIdx.store((m_readIdx.load(std::memory_order_relaxed) + 1) % N,
                                    std::memory_order_release);
                    ++m_overflowCount;
                }
                else
                {
                    m_size.fetch_add(1, std::memory_order_release);
                }
                m_writeIdx.store(next, std::memory_order_release);
            }
            return len;
        }

        qsizetype read(uint8_t* out, qsizetype maxLen)
        {
            qsizetype count = 0;
            while (count < maxLen && m_size.load(std::memory_order_acquire) > 0)
            {
                out[count++] = m_buffer[m_readIdx.load(std::memory_order_relaxed)];
                m_readIdx.store((m_readIdx.load(std::memory_order_relaxed) + 1) % N,
                                std::memory_order_release);
                m_size.fetch_sub(1, std::memory_order_release);
            }
            return count;
        }

        QByteArray peek(qsizetype maxLen) const
        {
            QByteArray result;
            qsizetype avail = available();
            qsizetype len = std::min(maxLen, avail);
            result.reserve(static_cast<int>(len));
            size_t r = m_readIdx.load(std::memory_order_acquire);
            for (qsizetype i = 0; i < len; ++i)
            {
                result.append(static_cast<char>(m_buffer[r]));
                r = (r + 1) % N;
            }
            return result;
        }

        qsizetype available() const
        {
            return m_size.load(std::memory_order_acquire);
        }

        qsizetype overflowCount() const
        {
            return m_overflowCount.load(std::memory_order_acquire);
        }

        void resetOverflowCount()
        {
            m_overflowCount.store(0, std::memory_order_release);
        }

        void clear()
        {
            m_writeIdx.store(0, std::memory_order_release);
            m_readIdx.store(0, std::memory_order_release);
            m_size.store(0, std::memory_order_release);
        }

        // KMP 模式匹配 — 构建失配跳转表
        static std::vector<int> buildKMPTable(const uint8_t* pattern, qsizetype len)
        {
            std::vector<int> lps(static_cast<size_t>(len), 0);
            int i = 1, j = 0;
            while (i < len)
            {
                if (pattern[i] == pattern[j])
                {
                    lps[static_cast<size_t>(i++)] = ++j;
                }
                else if (j > 0)
                {
                    j = lps[static_cast<size_t>(j - 1)];
                }
                else
                {
                    lps[static_cast<size_t>(i++)] = 0;
                }
            }
            return lps;
        }

        // KMP 搜索 — 在缓冲区中查找模式，返回匹配起始位置
        std::optional<qsizetype> findPatternKMP(const uint8_t* pattern, qsizetype patLen) const
        {
            if (patLen <= 0) return std::nullopt;
            if (available() < patLen) return std::nullopt;

            auto lps = buildKMPTable(pattern, patLen);
            qsizetype avail = available();
            size_t r = m_readIdx.load(std::memory_order_acquire);
            int j = 0;

            for (qsizetype i = 0; i < avail; ++i)
            {
                while (j > 0 && m_buffer[r] != pattern[j])
                    j = lps[static_cast<size_t>(j - 1)];
                if (m_buffer[r] == pattern[j]) ++j;
                if (j == patLen)
                    return i - patLen + 1; // 匹配起始位置
                r = (r + 1) % N;
            }
            return std::nullopt;
        }

        // 便捷重载：接受 C 字符串
        std::optional<qsizetype> findPatternKMP(const char* pattern, qsizetype patLen) const
        {
            return findPatternKMP(reinterpret_cast<const uint8_t*>(pattern), patLen);
        }

    private:
        std::array<uint8_t, N> m_buffer{};
        std::atomic<size_t> m_writeIdx;
        std::atomic<size_t> m_readIdx;
        std::atomic<qsizetype> m_overflowCount;
        std::atomic<qsizetype> m_size;
};
