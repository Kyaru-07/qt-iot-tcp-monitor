#include "protocol.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QStringList>

#include <cmath>
#include <limits>

namespace proto {

namespace {

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

// 判断 JSON 值是否是落在 [minValue, maxValue] 内的整数（Qt 里 JSON 数字统一是 double）。
bool readInteger(const QJsonValue &value, double minValue, double maxValue, double *out)
{
    if (!value.isDouble())
        return false;
    const double number = value.toDouble();
    if (!std::isfinite(number) || number != std::floor(number))
        return false;
    if (number < minValue || number > maxValue)
        return false;
    *out = number;
    return true;
}

QString jsonToString(const QJsonValue &value)
{
    if (value.isString())
        return value.toString();
    if (value.isBool())
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isDouble())
        return QString::number(value.toDouble());
    return QString::fromUtf8(QJsonDocument::fromVariant(value.toVariant()).toJson(QJsonDocument::Compact));
}

} // namespace

QString typeToString(Type t)
{
    switch (t) {
    case Type::Register:  return QStringLiteral("register");
    case Type::Telemetry: return QStringLiteral("telemetry");
    case Type::Heartbeat: return QStringLiteral("heartbeat");
    case Type::Command:   return QStringLiteral("command");
    case Type::Ack:       return QStringLiteral("ack");
    case Type::Error:     return QStringLiteral("error");
    case Type::Unknown:   break;
    }
    return QStringLiteral("unknown");
}

Type typeFromString(const QString &s)
{
    if (s == QLatin1String("register"))  return Type::Register;
    if (s == QLatin1String("telemetry")) return Type::Telemetry;
    if (s == QLatin1String("heartbeat")) return Type::Heartbeat;
    if (s == QLatin1String("command"))   return Type::Command;
    if (s == QLatin1String("ack"))       return Type::Ack;
    if (s == QLatin1String("error"))     return Type::Error;
    return Type::Unknown;
}

qint64 nowMs()
{
    return QDateTime::currentMSecsSinceEpoch();
}

QByteArray encode(const Message &m)
{
    if (m.deviceId.trimmed().isEmpty() || m.type == Type::Unknown)
        return {};

    QJsonObject o;
    o.insert(QStringLiteral("device_id"), m.deviceId.trimmed());
    o.insert(QStringLiteral("msg_type"), typeToString(m.type));
    o.insert(QStringLiteral("seq"), m.seq);
    const qint64 timestamp = m.timestamp > 0 ? m.timestamp : nowMs();
    o.insert(QStringLiteral("timestamp"), static_cast<double>(timestamp));
    o.insert(QStringLiteral("payload"), m.payload);

    QByteArray line = QJsonDocument(o).toJson(QJsonDocument::Compact);
    line.append('\n');
    return line;
}

bool decode(const QByteArray &line, Message &out, QString *error)
{
    if (line.size() > kMaxFrameBytes)
        return fail(error, QStringLiteral("报文超过 %1 字节上限").arg(kMaxFrameBytes));

    const QByteArray trimmed = line.trimmed();
    if (trimmed.isEmpty())
        return fail(error, QStringLiteral("空报文"));

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(trimmed, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(error, QStringLiteral("JSON 解析失败：%1（偏移 %2）")
                               .arg(parseError.errorString())
                               .arg(parseError.offset));
    if (!doc.isObject())
        return fail(error, QStringLiteral("报文顶层必须是 JSON 对象"));

    const QJsonObject o = doc.object();

    // device_id：必填，非空字符串
    const QJsonValue idValue = o.value(QStringLiteral("device_id"));
    if (!idValue.isString() || idValue.toString().trimmed().isEmpty())
        return fail(error, QStringLiteral("缺少或非法的 device_id"));

    // msg_type：必填，且在六种类型之内
    const QJsonValue typeValue = o.value(QStringLiteral("msg_type"));
    if (!typeValue.isString())
        return fail(error, QStringLiteral("缺少或非法的 msg_type"));
    const QString typeText = typeValue.toString();
    const Type type = typeFromString(typeText);
    if (type == Type::Unknown)
        return fail(error, QStringLiteral("未知 msg_type：%1").arg(typeText));

    // seq：非负整数
    double seq = 0;
    if (!readInteger(o.value(QStringLiteral("seq")), 0.0,
                     static_cast<double>(std::numeric_limits<int>::max()), &seq))
        return fail(error, QStringLiteral("缺少或非法的 seq（应为非负整数）"));

    // timestamp：Unix 毫秒整数（> 0）
    double timestamp = 0;
    if (!readInteger(o.value(QStringLiteral("timestamp")), 1.0, 9.0e15, &timestamp))
        return fail(error, QStringLiteral("缺少或非法的 timestamp（应为 Unix 毫秒整数）"));

    // payload：必填，对象类型
    const QJsonValue payloadValue = o.value(QStringLiteral("payload"));
    if (!payloadValue.isObject())
        return fail(error, QStringLiteral("缺少或非法的 payload（应为对象）"));
    const QJsonObject payload = payloadValue.toObject();

    // 按类型校验 payload 里的必备字段
    if (type == Type::Register) {
        const QJsonValue nameValue = payload.value(QStringLiteral("name"));
        if (!nameValue.isString() || nameValue.toString().trimmed().isEmpty())
            return fail(error, QStringLiteral("register 报文缺少 payload.name"));
        const QJsonValue firmwareValue = payload.value(QStringLiteral("firmware"));
        if (!firmwareValue.isUndefined() && !firmwareValue.isString())
            return fail(error, QStringLiteral("register.payload.firmware 应为字符串"));
        const QJsonValue intervalValue = payload.value(QStringLiteral("interval_ms"));
        double interval = 0;
        if (!intervalValue.isUndefined() && !intervalValue.isNull()
            && !readInteger(intervalValue, 1.0, 60000.0, &interval)) {
            return fail(error, QStringLiteral("register.payload.interval_ms 应为 1-60000 的整数"));
        }
    } else if (type == Type::Command) {
        const QJsonValue commandValue = payload.value(QStringLiteral("command"));
        if (!commandValue.isString() || commandValue.toString().trimmed().isEmpty())
            return fail(error, QStringLiteral("command 报文缺少 payload.command"));
        const QJsonValue paramsValue = payload.value(QStringLiteral("params"));
        if (!paramsValue.isUndefined() && !paramsValue.isNull() && !paramsValue.isObject())
            return fail(error, QStringLiteral("command.payload.params 应为对象"));
    } else if (type == Type::Ack) {
        const QJsonValue resultValue = payload.value(QStringLiteral("result"));
        const QString result = resultValue.toString();
        if (!resultValue.isString()
            || (result != QLatin1String("ok") && result != QLatin1String("error")))
            return fail(error, QStringLiteral("ack 报文 payload.result 应为 \"ok\" 或 \"error\""));
        if (result == QLatin1String("error")
            && payload.value(QStringLiteral("error")).toString().trimmed().isEmpty())
            return fail(error, QStringLiteral("ack 结果为 error 时缺少 payload.error 说明"));
    } else if (type == Type::Error) {
        const QJsonValue codeValue = payload.value(QStringLiteral("code"));
        double code = 0;
        if (!codeValue.isUndefined() && !codeValue.isNull()
            && !readInteger(codeValue, 0.0, 1.0e9, &code)) {
            return fail(error, QStringLiteral("error.payload.code 应为非负整数"));
        }
        const QJsonValue messageValue = payload.value(QStringLiteral("message"));
        if (!messageValue.isString() || messageValue.toString().trimmed().isEmpty())
            return fail(error, QStringLiteral("error 报文缺少 payload.message"));
    }

    Message result;
    result.deviceId = idValue.toString().trimmed();
    result.type = type;
    result.seq = static_cast<int>(seq);
    result.timestamp = static_cast<qint64>(timestamp);
    result.payload = payload;
    out = result;
    return true;
}

QString summarize(const Message &m)
{
    switch (m.type) {
    case Type::Register:
        return QStringLiteral("注册 %1（固件 %2，周期 %3 ms）")
            .arg(m.payload.value(QStringLiteral("name")).toString(QStringLiteral("-")),
                 m.payload.value(QStringLiteral("firmware")).toString(QStringLiteral("-")))
            .arg(m.payload.value(QStringLiteral("interval_ms")).toInt(0));
    case Type::Telemetry: {
        QStringList parts;
        const QJsonObject payload = m.payload;
        for (auto it = payload.constBegin(); it != payload.constEnd(); ++it)
            parts << QStringLiteral("%1=%2").arg(it.key(), jsonToString(it.value()));
        return parts.isEmpty() ? QStringLiteral("遥测（空）")
                               : QStringLiteral("遥测 ") + parts.join(QLatin1Char(' '));
    }
    case Type::Heartbeat:
        return QStringLiteral("心跳");
    case Type::Command:
        return QStringLiteral("命令 %1").arg(m.payload.value(QStringLiteral("command")).toString());
    case Type::Ack: {
        const QString result = m.payload.value(QStringLiteral("result")).toString();
        if (result == QLatin1String("error")) {
            return QStringLiteral("应答 seq=%1 失败：%2")
                .arg(m.seq)
                .arg(m.payload.value(QStringLiteral("error")).toString());
        }
        return QStringLiteral("应答 seq=%1 成功").arg(m.seq);
    }
    case Type::Error:
        return QStringLiteral("错误 %1：%2")
            .arg(m.payload.value(QStringLiteral("code")).toInt())
            .arg(m.payload.value(QStringLiteral("message")).toString());
    case Type::Unknown:
        break;
    }
    return QStringLiteral("未知消息");
}

} // namespace proto
