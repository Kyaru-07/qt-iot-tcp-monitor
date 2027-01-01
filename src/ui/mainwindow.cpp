#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QDebug>
#include <QStatusBar>

#include "device/devicemanager.h"
#include "net/tcpserver.h"

namespace  {
constexpr quint16 kListenPort =9000;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    ,m_tcpServer(new TcpServer(this))
    ,m_deviceManager(new DeviceManager(this))
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("TCP多设备通信监控平台"));
    resize(1200,720);

    connect(m_tcpServer, &TcpServer::messageReceived,
            this, &MainWindow::onMessageReceived);
    connect(m_tcpServer, &TcpServer::protocolError,
            this, &MainWindow::onProtocolError);
    connect(m_tcpServer, &TcpServer::clientConnected,
            this, &MainWindow::onClientConnected);
    connect(m_tcpServer, &TcpServer::clientDisconnected,
            this, &MainWindow::onClientDisconnected);

    connect(m_tcpServer, &TcpServer::messageReceived,
            m_deviceManager, &DeviceManager::onMessage);
    connect(m_tcpServer, &TcpServer::clientDisconnected,
            m_deviceManager, &DeviceManager::onClientDisconnected);

    connect(m_deviceManager, &DeviceManager::deviceAdded, this, [this](const DeviceInfo &info) {
        qInfo().noquote() << QStringLiteral("[设备上线] %1 %2").arg(info.deviceId, info.name);
        refreshStatus();
    });
    connect(m_deviceManager, &DeviceManager::deviceOffline, this, [this](const DeviceInfo &info) {
        qInfo().noquote() << QStringLiteral("[设备离线] %1").arg(info.deviceId);
        refreshStatus();
    });

    QString error;
    if (!m_tcpServer->start(kListenPort, &error)) {
        qWarning().noquote() << QStringLiteral("监听 %1 失败：%2").arg(kListenPort).arg(error);
        statusBar()->showMessage(QStringLiteral("监听 %1 失败：%2").arg(kListenPort).arg(error));
    } else {
        qInfo().noquote() << QStringLiteral("正在监听端口 %1").arg(m_tcpServer->port());
        refreshStatus();
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onMessageReceived(const proto::Message &m, const QString &peer, const QByteArray &raw)
{
    Q_UNUSED(raw)
    ++m_receivedCount;
    qInfo().noquote() << QStringLiteral("[%1] %2").arg(peer, proto::summarize(m));
    refreshStatus();
}

void MainWindow::onProtocolError(const QString &peer, const QString &reason, const QByteArray &raw)
{
    qWarning().noquote() << QStringLiteral("[解析错误] %1 %2 raw=%3")
                                .arg(peer, reason, QString::fromUtf8(raw.left(200)));
}

void MainWindow::onClientConnected(const QString &peer)
{
    qInfo().noquote() << QStringLiteral("[连接] %1").arg(peer);
}

void MainWindow::onClientDisconnected(const QString &peer, const QString &deviceId)
{
    qInfo().noquote() << QStringLiteral("[断开] %1 %2")
                             .arg(peer, deviceId.isEmpty() ? QStringLiteral("(未注册)") : deviceId);
}

void MainWindow::refreshStatus()
{
    statusBar()->showMessage(QStringLiteral("监听 %1 · 在线 %2 台 · 已接收 %3 条")
                                 .arg(m_tcpServer->port())
                                 .arg(m_deviceManager->onlineCount())
                                 .arg(m_receivedCount));
}
