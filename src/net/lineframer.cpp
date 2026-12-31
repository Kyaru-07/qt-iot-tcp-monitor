#include "lineframer.h"

LineFramer::LineFramer(int maxLineBytes)
    : m_maxLineBytes(maxLineBytes > 0 ? maxLineBytes : proto::kMaxFrameBytes)
{
}

QList<QByteArray> LineFramer::append(const QByteArray &data)
{
    QList<QByteArray> lines;
    qsizetype pos = 0;

    while (pos < data.size()) {
        if (m_discarding) {
            // 正在丢弃一个超长帧：跳到它的 '\n' 为止
            const qsizetype newline = data.indexOf('\n', pos);
            if (newline < 0)
                return lines;
            pos = newline + 1;
            m_discarding = false;
            continue;
        }

        const qsizetype newline = data.indexOf('\n', pos);
        if (newline < 0) {
            // 半包：先缓存；如果连同缓存已经超限，就清掉并进入丢弃状态
            m_buffer.append(data.constData() + pos, data.size() - pos);
            if (m_buffer.size() > m_maxLineBytes) {
                m_buffer.clear();
                m_discarding = true;
                ++m_droppedFrames;
            }
            break;
        }

        // 完整行：缓存 + 本段到换行之前的部分
        QByteArray line = m_buffer;
        line.append(data.constData() + pos, newline - pos);
        m_buffer.clear();
        pos = newline + 1;

        if (line.endsWith('\r'))
            line.chop(1);
        if (line.isEmpty())
            continue;   // 空行（例如客户端多发了一个 "\r\n"）直接忽略，不当作一帧
        if (line.size() > m_maxLineBytes) {
            ++m_droppedFrames;
            continue;
        }
        lines.append(line);
    }
    return lines;
}

void LineFramer::clear()
{
    m_buffer.clear();
    m_discarding = false;
}
