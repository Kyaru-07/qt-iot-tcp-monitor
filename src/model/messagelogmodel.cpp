#include "messagelogmodel.h"

#include <QBrush>
#include <QColor>
#include <QDate>
#include <QDateTime>

MessageLogModel::MessageLogModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int MessageLogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int MessageLogModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

bool MessageLogModel::matches(const LogEntry &entry) const
{
    if (!m_deviceFilter.isEmpty() && entry.deviceId != m_deviceFilter)
        return false;
    if (!m_typeFilter.isEmpty() && entry.type != m_typeFilter)
        return false;
    if (!m_keywordFilter.isEmpty()) {
        const bool inSummary = entry.summary.contains(m_keywordFilter, Qt::CaseInsensitive);
        const bool inRaw = QString::fromUtf8(entry.raw).contains(m_keywordFilter, Qt::CaseInsensitive);
        if (!inSummary && !inRaw)
            return false;
    }
    return true;
}

QVariant MessageLogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();
    const LogEntry &entry = m_entries.at(m_rows.at(index.row()));

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case ColTime:
            return QDateTime::fromMSecsSinceEpoch(entry.timestampMs).toString(QStringLiteral("HH:mm:ss"));
        case ColDirection:
            return entry.outgoing ? QStringLiteral("↓") : QStringLiteral("↑");
        case ColDevice:
            return entry.deviceId;
        case ColType:
            return entry.type;
        case ColSeq:
            return entry.seq > 0 ? QString::number(entry.seq) : QStringLiteral("—");
        case ColSummary:
            return entry.summary;
        default:
            break;
        }
        break;
    case Qt::ForegroundRole:
        if (index.column() == ColType && !entry.parsed)
            return QBrush(QColor(QStringLiteral("#c53030")));
        break;
    case Qt::ToolTipRole:
        if (index.column() == ColDirection)
            return entry.outgoing ? QStringLiteral("平台 → 设备") : QStringLiteral("设备 → 平台");
        break;
    case Qt::TextAlignmentRole:
        if (index.column() == ColTime || index.column() == ColDirection || index.column() == ColSeq)
            return int(Qt::AlignCenter);
        break;
    default:
        break;
    }
    return QVariant();
}

QVariant MessageLogModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
        return QVariant();
    switch (section) {
    case ColTime:
        return QStringLiteral("时间");
    case ColDirection:
        return QStringLiteral("方向");
    case ColDevice:
        return QStringLiteral("设备");
    case ColType:
        return QStringLiteral("类型");
    case ColSeq:
        return QStringLiteral("seq");
    case ColSummary:
        return QStringLiteral("摘要");
    default:
        return QVariant();
    }
}

void MessageLogModel::appendEntry(const LogEntry &entry)
{
    // 超过上限时丢弃最旧一条；若它当前可见，则先删掉第 0 行。
    if (m_entries.size() >= kMaxEntries) {
        if (!m_rows.isEmpty() && m_rows.first() == 0) {
            beginRemoveRows(QModelIndex(), 0, 0);
            m_rows.removeFirst();
            endRemoveRows();
        }
        m_entries.removeFirst();
        for (int &row : m_rows)
            --row;
    }

    const int entryIndex = m_entries.size();
    m_entries.append(entry);
    if (matches(entry)) {
        const int row = m_rows.size();
        beginInsertRows(QModelIndex(), row, row);
        m_rows.append(entryIndex);
        endInsertRows();
    }
}

void MessageLogModel::clearEntries()
{
    beginResetModel();
    m_entries.clear();
    m_rows.clear();
    endResetModel();
}

const LogEntry *MessageLogModel::entryAt(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return nullptr;
    return &m_entries.at(m_rows.at(row));
}

int MessageLogModel::todayCount() const
{
    const QDate today = QDate::currentDate();
    int count = 0;
    for (const LogEntry &entry : m_entries) {
        if (QDateTime::fromMSecsSinceEpoch(entry.timestampMs).date() == today)
            ++count;
    }
    return count;
}

void MessageLogModel::setDeviceFilter(const QString &deviceId)
{
    if (m_deviceFilter == deviceId)
        return;
    m_deviceFilter = deviceId;
    refilter();
}

void MessageLogModel::setTypeFilter(const QString &type)
{
    if (m_typeFilter == type)
        return;
    m_typeFilter = type;
    refilter();
}

void MessageLogModel::setKeywordFilter(const QString &keyword)
{
    if (m_keywordFilter == keyword)
        return;
    m_keywordFilter = keyword;
    refilter();
}

void MessageLogModel::refilter()
{
    beginResetModel();
    m_rows.clear();
    for (int i = 0; i < m_entries.size(); ++i) {
        if (matches(m_entries.at(i)))
            m_rows.append(i);
    }
    endResetModel();
}
