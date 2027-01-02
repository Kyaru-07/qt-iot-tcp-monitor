#ifndef OVERVIEWPAGE_H
#define OVERVIEWPAGE_H

#include <QWidget>

class QAbstractItemModel;

namespace Ui {
class OverviewPage;
}

class OverviewPage : public QWidget
{
    Q_OBJECT

public:
    explicit OverviewPage(QWidget *parent = nullptr);
    ~OverviewPage();

public slots:
    // 注入总览页「设备列表」的模型（DeviceTableModel）。
    void setDeviceModel(QAbstractItemModel *model);
    void updateDeviceCounts(int online, int offline);
    void updateTodayMessageCount(int count);
    // 供后续告警功能（心跳超时 / 命令超时）调用：把一条告警加进「最近告警」并更新计数。
    void appendAlarm(const QString &text);

private:
    void showEmptyAlarmHint();

    Ui::OverviewPage *ui;
    bool m_hasAlarm = false;
};

#endif // OVERVIEWPAGE_H
