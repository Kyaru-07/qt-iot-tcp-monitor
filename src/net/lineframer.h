#pragma once

#include <QByteArray>
#include <QList>

#include "core/protocol.h"

// 把 TCP 字节流按 '\n' 切成一行行（类似 std::getline 的流式版本）。
// - 支持粘包（一次 append 切出多行）与半包（跨多次 append 拼成一行）；
// - 容忍行尾 '\r'（CRLF）；空行（只有 "\r\n"）直接忽略；
// - 单行超过上限时整帧丢弃并计数，且不会无限占用内存（进入丢弃状态直到下一个 '\n'）。
class LineFramer
{
public:
    explicit LineFramer(int maxLineBytes = proto::kMaxFrameBytes);

    // 追加一段新收到的字节，返回这次能切出的完整行（不含 '\n'）。
    QList<QByteArray> append(const QByteArray &data);

    // 清空未完成的半包与丢弃状态（累计丢弃计数保留）。
    void clear();

    int droppedFrames() const { return m_droppedFrames; }
    int bufferedBytes() const { return static_cast<int>(m_buffer.size()); }
    bool isDiscarding() const { return m_discarding; }

private:
    QByteArray m_buffer;
    int m_maxLineBytes = proto::kMaxFrameBytes;
    int m_droppedFrames = 0;
    bool m_discarding = false;
};
