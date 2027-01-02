#ifndef LOGPAGE_H
#define LOGPAGE_H

#include <QList>
#include <QWidget>

#include "model/messagelogmodel.h"

namespace Ui {
class LogPage;
}

class LogPage : public QWidget
{
    Q_OBJECT

public:
    explicit LogPage(QWidget *parent = nullptr);
    ~LogPage();

    // 追加一条日志：暂停期间先缓存（并更新徽标），继续时再补进表格。
    void appendEntry(const LogEntry &entry);
    MessageLogModel *model() const { return m_model; }

private slots:
    void onPauseToggled(bool checked);
    void onClearClicked();
    void onFilterChanged();
    void onCurrentRowChanged(const QModelIndex &current);
    void updateFooter();

private:
    void updateBadge();
    void flushPending();
    void showDetail(int row);
    void clearDetail();

    Ui::LogPage *ui;
    MessageLogModel *m_model = nullptr;
    QList<LogEntry> m_pending;   // 暂停期间的新条目
    bool m_paused = false;
};

#endif // LOGPAGE_H
