#ifndef MESSAGELOGMODEL_H
#define MESSAGELOGMODEL_H

#include <QAbstractTableModel>
#include <QByteArray>
#include <QList>
#include <QString>

#include "core/protocol.h"

// 一条通信日志：收到的设备报文、解析失败记录，以及后续平台下发的命令（outgoing）。
struct LogEntry
{
    qint64 timestampMs = 0;
    bool outgoing = false;   // false = 设备 → 平台（↑），true = 平台 → 设备（↓）
    QString deviceId;
    QString type;            // register / telemetry / ... ；解析失败时为「解析错误」
    int seq = 0;
    QString summary;
    QByteArray raw;          // 原始一行报文（含 '\n'）
    bool parsed = false;     // true 时 message 有效
    proto::Message message;
};

// 日志页「通信日志」表格模型。
// - 最多保留 kMaxEntries 条，超出时丢弃最旧一条；
// - 支持按设备 / 类型 / 关键词过滤，过滤后的可见行用 m_rows 索引。
class MessageLogModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        ColTime = 0,
        ColDirection,
        ColDevice,
        ColType,
        ColSeq,
        ColSummary,
        ColumnCount
    };
    static constexpr int kMaxEntries = 5000;

    explicit MessageLogModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

    void appendEntry(const LogEntry &entry);
    void clearEntries();

    const LogEntry *entryAt(int row) const;   // row 为当前可见行
    int totalCount() const { return m_entries.size(); }
    int visibleCount() const { return m_rows.size(); }
    int todayCount() const;

    void setDeviceFilter(const QString &deviceId);   // 空 = 全部
    void setTypeFilter(const QString &type);         // 空 = 全部
    void setKeywordFilter(const QString &keyword);   // 空 = 全部

private:
    bool matches(const LogEntry &entry) const;
    void refilter();

    QList<LogEntry> m_entries;   // 全部条目，最旧在前
    QList<int> m_rows;           // 可见行 -> m_entries 下标（升序）
    QString m_deviceFilter;
    QString m_typeFilter;
    QString m_keywordFilter;
};

#endif // MESSAGELOGMODEL_H
