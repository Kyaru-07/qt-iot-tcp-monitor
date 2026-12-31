#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QList>

#include "simulatordevice.h"

namespace {

bool parseBoundedInt(const QString &text, int minValue, int maxValue, int *outValue)
{
    bool ok = false;
    const int value = text.toInt(&ok);
    if (!ok || value < minValue || value > maxValue)
        return false;
    *outValue = value;
    return true;
}

void addStringOption(QCommandLineParser &parser, const QString &name,
                     const QString &description, const QString &valueName,
                     const QString &defaultValue)
{
    parser.addOption(QCommandLineOption(QStringList{name}, description, valueName, defaultValue));
}

void addFlagOption(QCommandLineParser &parser, const QString &name, const QString &description)
{
    parser.addOption(QCommandLineOption(QStringList{name}, description));
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("iot-simulator"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(
        "TCP 多设备通信监控平台 - 独立设备模拟器\n"
        "每个模拟设备一条 TCP 连接：注册 → 周期遥测 → 心跳 → 命令应答（ack）。"));
    parser.addHelpOption();
    parser.addVersionOption();

    addStringOption(parser, QStringLiteral("host"), QStringLiteral("平台地址"),
                    QStringLiteral("host"), QStringLiteral("127.0.0.1"));
    addStringOption(parser, QStringLiteral("port"), QStringLiteral("平台端口"),
                    QStringLiteral("port"), QStringLiteral("9000"));
    addStringOption(parser, QStringLiteral("id"),
                    QStringLiteral("设备 ID 前缀，生成 <前缀>-001、<前缀>-002 …"),
                    QStringLiteral("prefix"), QStringLiteral("dev"));
    addStringOption(parser, QStringLiteral("count"), QStringLiteral("模拟设备数量（1–50）"),
                    QStringLiteral("n"), QStringLiteral("1"));
    addStringOption(parser, QStringLiteral("name"), QStringLiteral("设备名称（register 报文里）"),
                    QStringLiteral("name"), QStringLiteral("模拟温湿度节点"));
    addStringOption(parser, QStringLiteral("interval"),
                    QStringLiteral("遥测上报周期，毫秒（100–60000）"),
                    QStringLiteral("ms"), QStringLiteral("2000"));

    addFlagOption(parser, QStringLiteral("offline"),
                  QStringLiteral("演示断线：注册后断开连接，验证离线告警"));
    addFlagOption(parser, QStringLiteral("silent"),
                  QStringLiteral("演示心跳超时：注册后保持连接但不再发送报文"));
    addFlagOption(parser, QStringLiteral("no-ack"),
                  QStringLiteral("收到命令不应答，验证 5 秒命令超时"));
    addFlagOption(parser, QStringLiteral("split"),
                  QStringLiteral("每条报文拆两段发送，验证半包拼接"));

    parser.process(app);

    int port = 0;
    if (!parseBoundedInt(parser.value(QStringLiteral("port")), 1, 65535, &port)) {
        qCritical().noquote() << QStringLiteral("port 非法：%1（应为 1–65535）")
                                     .arg(parser.value(QStringLiteral("port")));
        return 2;
    }
    int count = 0;
    if (!parseBoundedInt(parser.value(QStringLiteral("count")), 1, 50, &count)) {
        qCritical().noquote() << QStringLiteral("count 非法：%1（应为 1–50）")
                                     .arg(parser.value(QStringLiteral("count")));
        return 2;
    }
    int intervalMs = 0;
    if (!parseBoundedInt(parser.value(QStringLiteral("interval")), 100, 60000, &intervalMs)) {
        qCritical().noquote() << QStringLiteral("interval 非法：%1（应为 100–60000 毫秒）")
                                     .arg(parser.value(QStringLiteral("interval")));
        return 2;
    }

    const QString host = parser.value(QStringLiteral("host"));
    const QString prefix = parser.value(QStringLiteral("id")).trimmed().isEmpty()
                               ? QStringLiteral("dev")
                               : parser.value(QStringLiteral("id")).trimmed();

    QList<SimulatorDevice *> devices;
    for (int i = 1; i <= count; ++i) {
        SimulatorDevice::Options options;
        options.host = host;
        options.port = static_cast<quint16>(port);
        options.deviceId = QStringLiteral("%1-%2").arg(prefix).arg(i, 3, 10, QLatin1Char('0'));
        options.name = parser.value(QStringLiteral("name"));
        options.intervalMs = intervalMs;
        options.offline = parser.isSet(QStringLiteral("offline"));
        options.silent = parser.isSet(QStringLiteral("silent"));
        options.noAck = parser.isSet(QStringLiteral("no-ack"));
        options.splitFrames = parser.isSet(QStringLiteral("split"));

        auto *device = new SimulatorDevice(options, &app);
        QObject::connect(device, &SimulatorDevice::logMessage, device,
                         [device](const QString &text) {
                             qInfo().noquote()
                                 << QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"))
                                 << QStringLiteral("[%1]").arg(device->deviceId()) << text;
                         });
        devices.append(device);
    }

    qInfo().noquote() << QStringLiteral("模拟器启动：%1 台设备 → %2:%3（Ctrl+C 退出）")
                             .arg(count)
                             .arg(host)
                             .arg(port);

    for (SimulatorDevice *device : devices)
        device->start();

    return app.exec();
}
