#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

// 协议 v1（见 README「通信协议 v1」）：UTF-8，一行一条 JSON，以 '\n' 结尾。
// 本模块只负责「单条报文」的编解码与摘要：不含 TCP、不含定时器，
// 因此模拟器与平台端可以共用同一份实现。
namespace proto {

enum class Type {
    Register,   // 设备 -> 平台：上线注册
    Telemetry,  // 设备 -> 平台：遥测数据
    Heartbeat,  // 设备 -> 平台：心跳
    Command,    // 平台 -> 设备：远程命令
    Ack,        // 设备 -> 平台：命令应答（seq 回填命令的 seq）
    Error,      // 双向：协议 / 解析错误通知
    Unknown
};

struct Message
{
    QString     deviceId;
    Type        type = Type::Unknown;
    int         seq = 0;
    qint64      timestamp = 0;   // Unix 毫秒；encode 时 <= 0 会自动填当前时间
    QJsonObject payload;
};

// 单帧最大字节数（不含行尾 '\n'）。
constexpr int kMaxFrameBytes = 64 * 1024;

QString typeToString(Type t);
Type    typeFromString(const QString &s);

qint64 nowMs();   // 当前 Unix 毫秒

// 序列化为一行 JSON 并以 '\n' 结尾；deviceId 为空或 type 为 Unknown 时返回空 QByteArray。
QByteArray encode(const Message &m);

// 解析一行（不含 '\n'，容忍行尾 '\r' 与首尾空白）。
// 失败返回 false 并把中文原因写入 error；失败时不修改 out。
bool decode(const QByteArray &line, Message &out, QString *error = nullptr);

// 日志 / 表格用的一行摘要。
QString summarize(const Message &m);

} // namespace proto
