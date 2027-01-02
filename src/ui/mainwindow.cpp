#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QDebug>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QVBoxLayout>

#include "device/devicemanager.h"
#include "logpage.h"
#include "model/devicetablemodel.h"
#include "net/tcpserver.h"
#include "overviewpage.h"

namespace  {
constexpr quint16 kListenPort =9000;

// 侧栏四个入口：文字与 Codicons 图标名按下标一一对应（图标取自 qrc 里的 SVG）。
constexpr int kNavCount = 4;
const char *const kNavTexts[kNavCount] = {"总览", "设备与控制", "通信日志", "历史与告警"};
const char *const kNavIcons[kNavCount] = {
    ":/icons/dashboard.svg",
    ":/icons/device-desktop.svg",
    ":/icons/output.svg",
    ":/icons/history.svg",
};

// 功能页尚未实现时用的占位页，保证 4 个导航入口都有对应页面。
QWidget *makePlaceholderPage(const QString &text, QWidget *parent)
{
    auto *page = new QWidget(parent);
    auto *layout = new QVBoxLayout(page);
    auto *label = new QLabel(text, page);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(QStringLiteral("color:#a0aec0; font-size:14pt;"));
    layout->addWidget(label);
    return page;
}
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
    setupPages();
    setupNavigation();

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

    // 设备表模型：设备上下线 / 遥测更新时自动刷新。
    m_deviceTableModel = new DeviceTableModel(this);
    connect(m_deviceManager, &DeviceManager::deviceAdded,
            m_deviceTableModel, &DeviceTableModel::onDeviceAdded);
    connect(m_deviceManager, &DeviceManager::deviceUpdated,
            m_deviceTableModel, &DeviceTableModel::onDeviceUpdated);
    connect(m_deviceManager, &DeviceManager::deviceOffline,
            m_deviceTableModel, &DeviceTableModel::onDeviceOffline);
    m_overviewPage->setDeviceModel(m_deviceTableModel);

    connect(m_deviceManager, &DeviceManager::deviceAdded, this, [this](const DeviceInfo &info) {
        qInfo().noquote() << QStringLiteral("[设备上线] %1 %2").arg(info.deviceId, info.name);
        refreshStatus();
    });
    connect(m_deviceManager, &DeviceManager::deviceUpdated, this, [this](const DeviceInfo &) {
        refreshStatus();
    });
    connect(m_deviceManager, &DeviceManager::deviceOffline, this, [this](const DeviceInfo &info) {
        qInfo().noquote() << QStringLiteral("[设备离线] %1").arg(info.deviceId);
        refreshStatus();
    });

    // 顶栏：端口输入框 + 开始/停止监听按钮 + 监听状态灯。
    connect(ui->btnListen, &QPushButton::clicked, this, &MainWindow::onListenClicked);
    ui->spinPort->setValue(kListenPort);

    // 启动时默认按 spinPort 的端口开始监听。
    QString error;
    const bool started = m_tcpServer->start(static_cast<quint16>(ui->spinPort->value()), &error);
    if (!started) {
        qWarning().noquote() << QStringLiteral("监听 %1 失败：%2")
                                    .arg(ui->spinPort->value()).arg(error);
    } else {
        qInfo().noquote() << QStringLiteral("正在监听端口 %1").arg(m_tcpServer->port());
    }
    updateListenUi(started ? QString() : error);
    refreshStatus();
    if (!started) {
        statusBar()->showMessage(QStringLiteral("监听 %1 失败：%2")
                                     .arg(ui->spinPort->value()).arg(error));
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onMessageReceived(const proto::Message &m, const QString &peer, const QByteArray &raw)
{
    ++m_receivedCount;
    qInfo().noquote() << QStringLiteral("[%1] %2").arg(peer, proto::summarize(m));

    LogEntry entry;
    entry.timestampMs = m.timestamp > 0 ? m.timestamp : proto::nowMs();
    entry.outgoing = false;
    entry.deviceId = m.deviceId;
    entry.type = proto::typeToString(m.type);
    entry.seq = m.seq;
    entry.summary = proto::summarize(m);
    entry.raw = raw;
    entry.parsed = true;
    entry.message = m;
    m_logPage->appendEntry(entry);

    refreshStatus();
}

void MainWindow::onProtocolError(const QString &peer, const QString &reason, const QByteArray &raw)
{
    qWarning().noquote() << QStringLiteral("[解析错误] %1 %2 raw=%3")
                                .arg(peer, reason, QString::fromUtf8(raw.left(200)));

    LogEntry entry;
    entry.timestampMs = proto::nowMs();
    entry.outgoing = false;
    entry.deviceId = peer;
    entry.type = QStringLiteral("解析错误");
    entry.summary = reason;
    entry.raw = raw;
    entry.parsed = false;
    m_logPage->appendEntry(entry);

    refreshStatus();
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

void MainWindow::onListenClicked()
{
    if (m_tcpServer->isListening()) {
        m_tcpServer->stop();
        updateListenUi();
        refreshStatus();
        return;
    }

    const quint16 port = static_cast<quint16>(ui->spinPort->value());
    QString error;
    if (!m_tcpServer->start(port, &error)) {
        qWarning().noquote() << QStringLiteral("监听 %1 失败：%2").arg(port).arg(error);
        updateListenUi(error);
        refreshStatus();
        statusBar()->showMessage(QStringLiteral("监听 %1 失败：%2").arg(port).arg(error));
        return;
    }

    qInfo().noquote() << QStringLiteral("正在监听端口 %1").arg(port);
    updateListenUi();
    refreshStatus();
}

void MainWindow::setupPages()
{
    // .ui 里的 page / page_2 只是 Designer 自动生成的占位页，统一清掉，按导航顺序用代码加入真实页面。
    while (ui->stackedPages->count() > 0) {
        QWidget *placeholder = ui->stackedPages->widget(0);
        ui->stackedPages->removeWidget(placeholder);
        delete placeholder;
    }

    m_overviewPage = new OverviewPage(this);
    m_logPage = new LogPage(this);
    ui->stackedPages->addWidget(m_overviewPage);
    ui->stackedPages->addWidget(makePlaceholderPage(QStringLiteral("设备与控制 · 待实现"), this));
    ui->stackedPages->addWidget(m_logPage);
    ui->stackedPages->addWidget(makePlaceholderPage(QStringLiteral("历史与告警 · 待实现"), this));
}

void MainWindow::setupNavigation()
{
    ui->listNav->setIconSize(QSize(18, 18));

    // 导航条目统一在代码里重建（图标 + 文字）。
    // 不要在 Designer 的「编辑列表窗口部件」对话框里给条目设置 icon：Qt Creator 20.0.1
    // 自带的 Qt6DesignerComponents 6.11.1 在该对话框的图标选择路径上会访问违例闪退。
    ui->listNav->clear();
    for (int i = 0; i < kNavCount; ++i) {
        auto *item = new QListWidgetItem(QIcon(QString::fromLatin1(kNavIcons[i])),
                                         QString::fromUtf8(kNavTexts[i]));
        ui->listNav->addItem(item);
    }

    // 导航项切换页面：页面加进 stackedPages 后自动生效。
    connect(ui->listNav, &QListWidget::currentRowChanged,
            ui->stackedPages, &QStackedWidget::setCurrentIndex);
    if (ui->listNav->count() > 0 && ui->listNav->currentRow() < 0)
        ui->listNav->setCurrentRow(0);
}

void MainWindow::updateListenUi(const QString &startError)
{
    const bool listening = m_tcpServer->isListening();
    ui->btnListen->setText(listening ? QStringLiteral("停止监听") : QStringLiteral("开始监听"));
    ui->spinPort->setEnabled(!listening);

    if (listening) {
        ui->labelListenStatus->setText(QStringLiteral("● 监听中 :%1").arg(m_tcpServer->port()));
        ui->labelListenStatus->setStyleSheet(QStringLiteral("color:#2f855a;"));
        ui->labelListenStatus->setToolTip(QString());
    } else if (!startError.isEmpty()) {
        ui->labelListenStatus->setText(QStringLiteral("● 启动失败"));
        ui->labelListenStatus->setStyleSheet(QStringLiteral("color:#c53030;"));
        ui->labelListenStatus->setToolTip(startError);
    } else {
        ui->labelListenStatus->setText(QStringLiteral("● 未监听"));
        ui->labelListenStatus->setStyleSheet(QStringLiteral("color:#a0aec0;"));
        ui->labelListenStatus->setToolTip(QString());
    }
}

void MainWindow::refreshStatus()
{
    const bool listening = m_tcpServer->isListening();
    const int total = m_deviceManager->devices().size();
    const int online = m_deviceManager->onlineCount();
    const int offline = total - online;
    const int today = m_logPage->model()->todayCount();

    statusBar()->showMessage(QStringLiteral("%1 · 在线 %2 台 / 离线 %3 台 · 今日消息 %4 条")
                                 .arg(listening ? QStringLiteral("监听 %1").arg(m_tcpServer->port())
                                                : QStringLiteral("未监听"))
                                 .arg(online)
                                 .arg(offline)
                                 .arg(today));

    ui->labelSummary->setText(QStringLiteral("%1 在线 / %2 离线").arg(online).arg(offline));
    m_overviewPage->updateDeviceCounts(online, offline);
    m_overviewPage->updateTodayMessageCount(today);
}
