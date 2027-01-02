#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

#include "core/protocol.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class TcpServer;
class DeviceManager;
class DeviceTableModel;
class OverviewPage;
class LogPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onMessageReceived(const proto::Message &m,const QString &peer,const QByteArray &raw);
    void onProtocolError(const QString &peer,const QString &reason,const QByteArray &raw);
    void onClientConnected(const QString &peer);
    void onClientDisconnected(const QString &peer,const QString &deviceId);
    void onListenClicked();
    void refreshStatus();

private:
    void setupPages();
    void setupNavigation();
    void updateListenUi(const QString &startError = QString());

    Ui::MainWindow *ui;
    OverviewPage *m_overviewPage=nullptr;
    LogPage *m_logPage=nullptr;
    TcpServer *m_tcpServer=nullptr;
    DeviceManager *m_deviceManager=nullptr;
    DeviceTableModel *m_deviceTableModel=nullptr;
    int m_receivedCount=0;
};
#endif // MAINWINDOW_H
