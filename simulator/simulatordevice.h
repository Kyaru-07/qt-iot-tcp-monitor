#pragma once

#include <QAbstractSocket>
#include <QJsonObject>
#include <QObject>
#include <QQueue>
#include <QTimer>

#include "core/protocol.h"
#include "net/lineframer.h"

class QTcpSocket;

// 一台模拟设备：自己一条 TCP 连接，周期上报遥测/心跳，并对平台命令回 ack。
// 支持故障注入（见 Options），用于验证平台的离线告警、命令超时与半包拼接。
class SimulatorDevice : public QObject
{
    Q_OBJECT
public:
    struct Options {
        QString host = QStringLiteral("127.0.0.1");
        quint16 port = 9000;
        QString deviceId = QStringLiteral("dev-001");
        QString name = QStringLiteral("模拟温湿度节点");
        QString firmware = QStringLiteral("1.0");
        int     intervalMs = 2000;    // 遥测周期
        int     heartbeatMs = 2000;   // 心跳周期
        bool    offline = false;      // 注册后断开连接（演示离线告警）
        bool    silent = false;       // 注册后保持连接但不再发报文（演示心跳超时）
        bool    noAck = false;        // 收到命令不应答（演示命令超时）
        bool    splitFrames = false;  // 每条报文拆两段发送（演示半包拼接）
    };

    explicit SimulatorDevice(const Options &options, QObject *parent = nullptr);

    const QString &deviceId() const { return m_options.deviceId; }

public slots:
    void start();
    void stop();

signals:
    void logMessage(const QString &text);

private slots:
    void onConnected();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onReadyRead();
    void onTelemetryTimeout();
    void onHeartbeatTimeout();

private:
    proto::Message makeMessage(proto::Type type,
                               const QJsonObject &payload = QJsonObject());
    void send(proto::Message message);
    void pumpSplitQueue();
    void handleIncoming(const QByteArray &line);
    void handleCommand(const proto::Message &command);
    void sendAck(int seq, const QJsonObject &payload);
    void scheduleReconnect();

    Options m_options;
    QTcpSocket *m_socket = nullptr;
    LineFramer m_framer;
    QTimer m_telemetryTimer;
    QTimer m_heartbeatTimer;
    QQueue<QByteArray> m_splitQueue;
    bool m_splitSending = false;
    proto::Message m_lastTelemetry;
    int m_seq = 0;
    int m_telemetryCount = 0;
    bool m_stopping = false;
    bool m_reconnectScheduled = false;
};
