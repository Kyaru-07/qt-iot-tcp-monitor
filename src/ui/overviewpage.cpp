#include "overviewpage.h"
#include "ui_overviewpage.h"

#include <QBrush>
#include <QColor>
#include <QHeaderView>
#include <QListWidgetItem>

OverviewPage::OverviewPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::OverviewPage)
{
    ui->setupUi(this);

    ui->tableViewDevices->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableViewDevices->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableViewDevices->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableViewDevices->setAlternatingRowColors(true);
    ui->tableViewDevices->verticalHeader()->setVisible(false);
    ui->tableViewDevices->horizontalHeader()->setStretchLastSection(true);

    showEmptyAlarmHint();
    updateDeviceCounts(0, 0);
    updateTodayMessageCount(0);
}

OverviewPage::~OverviewPage()
{
    delete ui;
}

void OverviewPage::setDeviceModel(QAbstractItemModel *model)
{
    ui->tableViewDevices->setModel(model);

    QHeaderView *header = ui->tableViewDevices->horizontalHeader();
    // 前 6 列按内容自适应，最后一列（消息数）吃满剩余宽度。
    for (int c = 0; c < header->count() - 1; ++c)
        header->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(header->count() - 1, QHeaderView::Stretch);
}

void OverviewPage::updateDeviceCounts(int online, int offline)
{
    ui->labelOnlineCount->setText(QString::number(online));
    ui->labelOfflineCount->setText(QString::number(offline));
}

void OverviewPage::updateTodayMessageCount(int count)
{
    ui->labelTodayCount->setText(QString::number(count));
}

void OverviewPage::appendAlarm(const QString &text)
{
    if (!m_hasAlarm) {
        ui->listRecentAlarms->clear();
        m_hasAlarm = true;
    }

    auto *item = new QListWidgetItem(text);
    item->setToolTip(text);
    ui->listRecentAlarms->insertItem(0, item);   // 最新的在最上面
    while (ui->listRecentAlarms->count() > 50)
        delete ui->listRecentAlarms->takeItem(ui->listRecentAlarms->count() - 1);

    ui->labelAlarmCount->setText(QString::number(ui->listRecentAlarms->count()));
}

void OverviewPage::showEmptyAlarmHint()
{
    auto *hint = new QListWidgetItem(QStringLiteral("暂无告警"));
    hint->setForeground(QBrush(QColor(QStringLiteral("#a0aec0"))));
    hint->setFlags(Qt::NoItemFlags);
    ui->listRecentAlarms->addItem(hint);
    ui->labelAlarmCount->setText(QStringLiteral("0"));
}
