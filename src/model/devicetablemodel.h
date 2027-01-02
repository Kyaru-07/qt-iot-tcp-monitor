#ifndef DEVICETABLEMODEL_H
#define DEVICETABLEMODEL_H

#include <QAbstractTableModel>
#include <QHash>
#include <QList>

#include "device/devicemanager.h"

// 总览页「设备列表」表格模型：把 DeviceManager 的设备信息映射成 7 列。
class DeviceTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        ColStatus = 0,   // ● 在线 / ○ 离线
        ColDeviceId,
        ColName,
        ColFirmware,
        ColLastSeen,
        ColTemperature,
        ColMessageCount,
        ColumnCount
    };

    explicit DeviceTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

public slots:
    void onDeviceAdded(const DeviceInfo &info);
    void onDeviceUpdated(const DeviceInfo &info);
    void onDeviceOffline(const DeviceInfo &info);

private:
    int rowOf(const QString &deviceId) const;
    void upsert(const DeviceInfo &info);

    QList<QString> m_order;                 // 行顺序：按首次出现先后
    QHash<QString, DeviceInfo> m_devices;
};

#endif // DEVICETABLEMODEL_H
