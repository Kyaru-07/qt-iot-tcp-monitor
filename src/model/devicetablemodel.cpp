#include "devicetablemodel.h"

#include <QBrush>
#include <QColor>
#include <QDate>
#include <QDateTime>

namespace {

QString formatLastSeen(qint64 ms)
{
    if (ms <= 0)
        return QStringLiteral("—");
    const QDateTime t = QDateTime::fromMSecsSinceEpoch(ms);
    if (t.date() == QDate::currentDate())
        return t.toString(QStringLiteral("HH:mm:ss"));
    return t.toString(QStringLiteral("MM-dd HH:mm:ss"));
}

} // namespace

DeviceTableModel::DeviceTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int DeviceTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_order.size();
}

int DeviceTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

int DeviceTableModel::rowOf(const QString &deviceId) const
{
    return m_order.indexOf(deviceId);
}

QVariant DeviceTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_order.size())
        return QVariant();
    const DeviceInfo info = m_devices.value(m_order.at(index.row()));

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case ColStatus:
            return info.online ? QStringLiteral("●") : QStringLiteral("○");
        case ColDeviceId:
            return info.deviceId;
        case ColName:
            return info.name.isEmpty() ? QStringLiteral("—") : info.name;
        case ColFirmware:
            return info.firmware.isEmpty() ? QStringLiteral("—") : info.firmware;
        case ColLastSeen:
            return formatLastSeen(info.lastSeen);
        case ColTemperature:
            return info.hasTelemetry
                       ? QStringLiteral("%1 ℃").arg(info.temperature, 0, 'f', 1)
                       : QStringLiteral("—");
        case ColMessageCount:
            return info.messageCount;
        default:
            break;
        }
        break;
    case Qt::ForegroundRole:
        if (index.column() == ColStatus) {
            return QBrush(info.online ? QColor(QStringLiteral("#2f855a"))
                                      : QColor(QStringLiteral("#a0aec0")));
        }
        break;
    case Qt::TextAlignmentRole:
        switch (index.column()) {
        case ColStatus:
            return int(Qt::AlignCenter);
        case ColTemperature:
        case ColMessageCount:
            return int(Qt::AlignRight | Qt::AlignVCenter);
        default:
            break;
        }
        break;
    case Qt::ToolTipRole:
        if (index.column() == ColStatus)
            return info.online ? QStringLiteral("在线") : QStringLiteral("离线");
        break;
    default:
        break;
    }
    return QVariant();
}

QVariant DeviceTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
        return QVariant();
    switch (section) {
    case ColStatus:
        return QStringLiteral("状态");
    case ColDeviceId:
        return QStringLiteral("设备 ID");
    case ColName:
        return QStringLiteral("名称");
    case ColFirmware:
        return QStringLiteral("固件");
    case ColLastSeen:
        return QStringLiteral("最后通信");
    case ColTemperature:
        return QStringLiteral("温度");
    case ColMessageCount:
        return QStringLiteral("消息数");
    default:
        return QVariant();
    }
}

void DeviceTableModel::onDeviceAdded(const DeviceInfo &info)
{
    upsert(info);
}

void DeviceTableModel::onDeviceUpdated(const DeviceInfo &info)
{
    upsert(info);
}

void DeviceTableModel::onDeviceOffline(const DeviceInfo &info)
{
    upsert(info);
}

void DeviceTableModel::upsert(const DeviceInfo &info)
{
    if (info.deviceId.isEmpty())
        return;

    if (!m_devices.contains(info.deviceId)) {
        const int row = m_order.size();
        beginInsertRows(QModelIndex(), row, row);
        m_order.append(info.deviceId);
        m_devices.insert(info.deviceId, info);
        endInsertRows();
        return;
    }

    m_devices.insert(info.deviceId, info);
    const int row = rowOf(info.deviceId);
    if (row >= 0)
        emit dataChanged(index(row, 0), index(row, ColumnCount - 1));
}
