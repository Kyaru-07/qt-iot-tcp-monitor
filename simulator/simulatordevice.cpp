#include "simulatordevice.h"

#include <QDateTime>
#include <QTcpSocket>
#include <QtMath>

#include <cmath>

SimulatorDevice::SimulatorDevice(const Options &options, QObject *parent)
    : QObject(parent)
    , m_options(options)
    , m_socket(new QTcpSocket(this))
    , m_framer(proto::kMaxFrameBytes)
{
    connect(m_socket, &QTcpSocket::connected, this, &SimulatorDevice::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &SimulatorDevice::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &SimulatorDevice::onReadyRead);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &SimulatorDevice::onSocketError);
    connect(&m_telemetryTimer, &QTimer::timeout, this, &SimulatorDevice::onTelemetryTimeout);
    connect(&m_heartbeatTimer, &QTimer::timeout, this, &SimulatorDevice::onHeartbeatTimeout);
}

void SimulatorDevice::start()
{
    m_stopping = false;
    emit logMessage(QStringLiteral("连接 %1:%2 …").arg(m_options.host).arg(m_options.port));
    m_socket->connectToHost(m_options.host, m_options.port);
}

void SimulatorDevice::stop()
{
    m_stopping = true;
    m_telemetryTimer.stop();
    m_heartbeatTimer.stop();
    m_socket->abort();
}

void SimulatorDevice::onConnected()
{
    emit logMessage(QStringLiteral("已连接"));

    QJsonObject registerPayload;
    registerPayload.insert(QStringLiteral("name"), m_options.name);
    registerPayload.insert(QStringLiteral("firmware"), m_options.firmware);
    registerPayload.insert(QStringLiteral("interval_ms"), m_options.intervalMs);
    send(makeMessage(proto::Type::Register, registerPayload));

    if (m_options.offline) {
        emit logMessage(QStringLiteral("offline：注册后断开连接（模拟设备掉线）"));
        QTimer::singleShot(600, this, [this]() {
            if (m_socket->state() == QAbstractSocket::ConnectedState)
                m_socket->disconnectFromHost();
        });
        return;
    }

    if (m_options.silent) {
        emit logMessage(QStringLiteral("silent：注册后保持连接但不再发送报文（等平台心跳超时判离线）"));
        return;
    }

    m_telemetryTimer.start(m_options.intervalMs);
    m_heartbeatTimer.start(m_options.heartbeatMs);
    // 连接后先补发一条遥测，界面不用等一个周期才有数据
    QTimer::singleShot(300, this, &SimulatorDevice::onTelemetryTimeout);
}

void SimulatorDevice::onDisconnected()
{
    m_telemetryTimer.stop();
    m_heartbeatTimer.stop();
    m_splitQueue.clear();
    emit logMessage(QStringLiteral("连接已断开"));
    scheduleReconnect();
}

void SimulatorDevice::onSocketError(QAbstractSocket::SocketError)
{
    emit logMessage(QStringLiteral("连接错误：%1").arg(m_socket->errorString()));
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        scheduleReconnect();
}

void SimulatorDevice::scheduleReconnect()
{
    if (m_stopping || m_options.offline || m_reconnectScheduled)
        return;
    m_reconnectScheduled = true;
    emit logMessage(QStringLiteral("2 秒后重连…"));
    QTimer::singleShot(2000, this, [this]() {
        m_reconnectScheduled = false;
        if (m_stopping || m_options.offline)
            return;
        m_framer.clear();
        m_socket->connectToHost(m_options.host, m_options.port);
    });
}

void SimulatorDevice::onReadyRead()
{
    const QByteArray chunk = m_socket->readAll();
    const QList<QByteArray> lines = m_framer.append(chunk);
    for (const QByteArray &line : lines)
        handleIncoming(line);
    // 平台发来的单行超过 64KB 时会被丢弃，这里把计数即时打印出来，便于验证异常处理
    if (m_framer.droppedFrames() > 0)
        emit logMessage(QStringLiteral("← 已丢弃超长帧，累计 %1 帧").arg(m_framer.droppedFrames()));
}

void SimulatorDevice::handleIncoming(const QByteArray &line)
{
    proto::Message message;
    QString error;
    if (!proto::decode(line, message, &error)) {
        emit logMessage(QStringLiteral("← 解析失败：%1").arg(error));
        return;
    }

    if (message.type == proto::Type::Command) {
        handleCommand(message);
    } else if (message.type == proto::Type::Error) {
        emit logMessage(QStringLiteral("← 平台报错：%1").arg(proto::summarize(message)));
    } else {
        emit logMessage(QStringLiteral("← %1").arg(proto::summarize(message)));
    }
}

void SimulatorDevice::handleCommand(const proto::Message &command)
{
    const QString name = command.payload.value(QStringLiteral("command")).toString();
    emit logMessage(QStringLiteral("← 命令 seq=%1 %2").arg(command.seq).arg(name));

    if (m_options.noAck) {
        emit logMessage(QStringLiteral("--no-ack：收到命令但不应答"));
        return;
    }
    if (m_options.silent) {
        emit logMessage(QStringLiteral("silent：收到命令但不应答"));
        return;
    }

    QJsonObject payload;
    if (name == QLatin1String("read_data")) {
        payload.insert(QStringLiteral("result"), QStringLiteral("ok"));
        payload.insert(QStringLiteral("data"), m_lastTelemetry.payload);
    } else if (name == QLatin1String("set_interval")) {
        const QJsonObject params = command.payload.value(QStringLiteral("params")).toObject();
        const int intervalMs = params.value(QStringLiteral("interval_ms")).toInt(-1);
        if (intervalMs < 100 || intervalMs > 60000) {
            payload.insert(QStringLiteral("result"), QStringLiteral("error"));
            payload.insert(QStringLiteral("error"), QStringLiteral("interval_ms 应在 100~60000 之间"));
        } else {
            m_options.intervalMs = intervalMs;
            if (m_telemetryTimer.isActive())
                m_telemetryTimer.setInterval(intervalMs);
            payload.insert(QStringLiteral("result"), QStringLiteral("ok"));
            payload.insert(QStringLiteral("data"),
                           QJsonObject{{QStringLiteral("interval_ms"), intervalMs}});
        }
    } else {
        payload.insert(QStringLiteral("result"), QStringLiteral("error"));
        payload.insert(QStringLiteral("error"), QStringLiteral("unsupported command: %1").arg(name));
    }

    sendAck(command.seq, payload);
}

void SimulatorDevice::sendAck(int seq, const QJsonObject &payload)
{
    proto::Message ack;
    ack.deviceId = m_options.deviceId;
    ack.type = proto::Type::Ack;
    ack.seq = seq;   // 回填命令的 seq
    ack.timestamp = QDateTime::currentMSecsSinceEpoch();
    ack.payload = payload;
    send(ack);
}

proto::Message SimulatorDevice::makeMessage(proto::Type type, const QJsonObject &payload)
{
    proto::Message message;
    message.deviceId = m_options.deviceId;
    message.type = type;
    message.seq = ++m_seq;
    message.timestamp = QDateTime::currentMSecsSinceEpoch();
    message.payload = payload;
    return message;
}

void SimulatorDevice::send(proto::Message message)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    const QByteArray line = proto::encode(message);
    if (line.isEmpty()) {
        emit logMessage(QStringLiteral("编码失败：deviceId 为空或消息类型未知"));
        return;
    }
    emit logMessage(QStringLiteral("→ %1 seq=%2").arg(proto::typeToString(message.type)).arg(message.seq));

    if (!m_options.splitFrames) {
        m_socket->write(line);
        return;
    }

    // --split：把一帧拆成两段、中间隔 60 ms 发送，用来验证平台的半包拼接。
    // 用队列串行化，避免不同定时器同时触发时把两帧的“前半段”插到一起。
    m_splitQueue.enqueue(line);
    pumpSplitQueue();
}

void SimulatorDevice::pumpSplitQueue()
{
    if (m_splitSending || m_splitQueue.isEmpty())
        return;
    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        m_splitQueue.clear();
        return;
    }

    m_splitSending = true;
    const QByteArray line = m_splitQueue.dequeue();
    const qsizetype cut = line.size() / 2;
    m_socket->write(line.left(cut));
    m_socket->flush();

    QTimer::singleShot(60, this, [this, line, cut]() {
        if (m_socket->state() == QAbstractSocket::ConnectedState) {
            m_socket->write(line.mid(cut));
            m_socket->flush();
        }
        m_splitSending = false;
        pumpSplitQueue();
    });
}

void SimulatorDevice::onTelemetryTimeout()
{
    if (m_options.offline || m_options.silent)
        return;

    // 缓慢波动的模拟值（不用随机数，方便截图复现）
    const double phase = m_telemetryCount * 0.35;
    const double temperature = std::round((25.0 + qSin(phase)) * 10.0) / 10.0;
    const double humidity = std::round((48.0 + 5.0 * qSin(phase * 0.7)) * 10.0) / 10.0;
    const double voltage = std::round((3.7 + 0.05 * qSin(phase * 1.3)) * 100.0) / 100.0;

    QJsonObject payload;
    payload.insert(QStringLiteral("temperature"), temperature);
    payload.insert(QStringLiteral("humidity"), humidity);
    payload.insert(QStringLiteral("voltage"), voltage);
    ++m_telemetryCount;

    const proto::Message message = makeMessage(proto::Type::Telemetry, payload);
    m_lastTelemetry = message;
    send(message);
}

void SimulatorDevice::onHeartbeatTimeout()
{
    if (m_options.offline || m_options.silent)
        return;
    send(makeMessage(proto::Type::Heartbeat));
}
