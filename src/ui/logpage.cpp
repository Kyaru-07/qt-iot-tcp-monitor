#include "logpage.h"
#include "ui_logpage.h"

#include <QDateTime>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QTableWidgetItem>

namespace {

QString payloadValueText(const QJsonValue &value)
{
    if (value.isString())
        return value.toString();
    if (value.isDouble())
        return QString::number(value.toDouble());
    if (value.isBool())
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isObject())
        return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    if (value.isArray())
        return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    return QStringLiteral("null");
}

} // namespace

LogPage::LogPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::LogPage)
{
    ui->setupUi(this);

    m_model = new MessageLogModel(this);

    ui->labelPausedBadge->setVisible(false);

    // 解析结果表格：两列「字段 / 值」，由日志选中行时填充。
    ui->tableParsed->setColumnCount(2);
    ui->tableParsed->setHorizontalHeaderLabels({QStringLiteral("字段"), QStringLiteral("值")});
    ui->tableParsed->horizontalHeader()->setStretchLastSection(true);
    ui->tableParsed->verticalHeader()->setVisible(false);
    ui->tableParsed->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableParsed->setSelectionBehavior(QAbstractItemView::SelectRows);

    // 主表与右侧详情默认 3:2。
    ui->splitterLog->setSizes({460, 420});

    // 日志主表绑定模型。
    ui->tableViewLog->setModel(m_model);
    ui->tableViewLog->verticalHeader()->setVisible(false);
    ui->tableViewLog->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableViewLog->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableViewLog->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableViewLog->setAlternatingRowColors(true);
    QHeaderView *header = ui->tableViewLog->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::ResizeToContents);
    header->setSectionResizeMode(MessageLogModel::ColSummary, QHeaderView::Stretch);

    connect(ui->tableViewLog->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, &LogPage::onCurrentRowChanged);
    connect(ui->btnPause, &QPushButton::toggled, this, &LogPage::onPauseToggled);
    connect(ui->btnClear, &QPushButton::clicked, this, &LogPage::onClearClicked);
    connect(ui->comboDevice, &QComboBox::currentIndexChanged, this, &LogPage::onFilterChanged);
    connect(ui->comboType, &QComboBox::currentIndexChanged, this, &LogPage::onFilterChanged);
    connect(ui->editKeyword, &QLineEdit::textChanged, this, &LogPage::onFilterChanged);
    connect(m_model, &QAbstractItemModel::rowsInserted, this, &LogPage::updateFooter);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, &LogPage::updateFooter);
    connect(m_model, &QAbstractItemModel::modelReset, this, &LogPage::updateFooter);

    updateFooter();
}

LogPage::~LogPage()
{
    delete ui;
}

void LogPage::appendEntry(const LogEntry &entry)
{
    // 新出现的设备同步进「设备」下拉框（不改变当前选择）。
    if (!entry.deviceId.isEmpty() && ui->comboDevice->findText(entry.deviceId) < 0)
        ui->comboDevice->addItem(entry.deviceId);

    if (m_paused) {
        if (m_pending.size() >= MessageLogModel::kMaxEntries)
            m_pending.removeFirst();
        m_pending.append(entry);
        updateBadge();
        return;
    }

    m_model->appendEntry(entry);
    ui->tableViewLog->scrollToBottom();
}

void LogPage::onPauseToggled(bool checked)
{
    m_paused = checked;
    ui->btnPause->setText(checked ? QStringLiteral("继续") : QStringLiteral("暂停"));

    if (!checked) {
        flushPending();
        ui->labelPausedBadge->setVisible(false);
    } else {
        updateBadge();
    }
}

void LogPage::onClearClicked()
{
    if (m_model->totalCount() == 0 && m_pending.isEmpty())
        return;

    const auto answer = QMessageBox::question(this, QStringLiteral("清空日志"),
                                              QStringLiteral("清空全部通信日志？此操作不可恢复。"));
    if (answer != QMessageBox::Yes)
        return;

    m_pending.clear();
    m_model->clearEntries();
    clearDetail();
    updateBadge();
    updateFooter();
}

void LogPage::onFilterChanged()
{
    auto pick = [](const QComboBox *box) {
        const QString text = box->currentText();
        return text == QStringLiteral("全部") ? QString() : text;
    };

    m_model->setDeviceFilter(pick(ui->comboDevice));
    m_model->setTypeFilter(pick(ui->comboType));
    m_model->setKeywordFilter(ui->editKeyword->text().trimmed());

    clearDetail();
    ui->tableViewLog->scrollToBottom();
    updateFooter();
}

void LogPage::onCurrentRowChanged(const QModelIndex &current)
{
    if (!current.isValid()) {
        clearDetail();
        return;
    }
    showDetail(current.row());
}

void LogPage::updateFooter()
{
    ui->labelLogFooter->setText(QStringLiteral("共 %1 条 · 上限 %2 条")
                                    .arg(m_model->totalCount())
                                    .arg(MessageLogModel::kMaxEntries));
}

void LogPage::updateBadge()
{
    if (!m_paused) {
        ui->labelPausedBadge->setVisible(false);
        return;
    }
    ui->labelPausedBadge->setText(QStringLiteral("已暂停 · %1条新信息").arg(m_pending.size()));
    ui->labelPausedBadge->setVisible(true);
}

void LogPage::flushPending()
{
    if (m_pending.isEmpty())
        return;

    // 暂停太久时只补进最近 kMaxEntries 条。
    if (m_pending.size() > MessageLogModel::kMaxEntries)
        m_pending = m_pending.mid(m_pending.size() - MessageLogModel::kMaxEntries);

    for (const LogEntry &entry : m_pending)
        m_model->appendEntry(entry);
    m_pending.clear();
    ui->tableViewLog->scrollToBottom();
}

void LogPage::showDetail(int row)
{
    const LogEntry *entry = m_model->entryAt(row);
    if (!entry) {
        clearDetail();
        return;
    }

    ui->editRaw->setPlainText(QString::fromUtf8(entry->raw));

    ui->tableParsed->setRowCount(0);
    auto addRow = [this](const QString &key, const QString &value) {
        const int r = ui->tableParsed->rowCount();
        ui->tableParsed->insertRow(r);
        ui->tableParsed->setItem(r, 0, new QTableWidgetItem(key));
        ui->tableParsed->setItem(r, 1, new QTableWidgetItem(value));
    };

    if (!entry->parsed) {
        addRow(QStringLiteral("解析"), QStringLiteral("失败：%1").arg(entry->summary));
        return;
    }

    addRow(QStringLiteral("device_id"), entry->message.deviceId);
    addRow(QStringLiteral("msg_type"), proto::typeToString(entry->message.type));
    addRow(QStringLiteral("seq"), QString::number(entry->message.seq));
    addRow(QStringLiteral("timestamp"),
           QStringLiteral("%1 (%2)")
               .arg(entry->message.timestamp)
               .arg(QDateTime::fromMSecsSinceEpoch(entry->message.timestamp)
                        .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));

    const QJsonObject payload = entry->message.payload;
    for (auto it = payload.constBegin(); it != payload.constEnd(); ++it)
        addRow(QStringLiteral("payload.%1").arg(it.key()), payloadValueText(it.value()));
}

void LogPage::clearDetail()
{
    ui->editRaw->clear();
    ui->tableParsed->setRowCount(0);
}
