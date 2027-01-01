#ifndef DEVICEMANAGER_H
#define DEVICEMANAGER_H

#include <QObject>
#include <QHash>
#include "core/protocol.h"

struct DeviceInfo{
    QString deviceId;
    QString name;
    QString firmware;
    QString peer;
    int intervalMs=0;

    bool online=false;
    qint64 registeredAt=0;
    qint64 lastSeen=0;
    int messageCount=0;

    bool hasTelemetry=false;
    qint64 telemetryAt=0;
    double temperature=0.0;
    double humidity=0.0;
    double voltage=0.0;
};

class DeviceManager:public QObject
{
    Q_OBJECT
public:
    explicit DeviceManager(QObject *parent=nullptr);

    const QHash<QString,DeviceInfo> &devices() const {
        return m_devices;
    }
    const DeviceInfo *device(const QString &deviceId) const;
    int onlineCount() const;

public slots:
    void onMessage(const proto::Message &m,const QString &peer);
    void onClientDisconnected(const QString &peer,const QString &deviceId);

signals:
    void deviceAdded(const DeviceInfo &info);
    void deviceUpdated(const DeviceInfo &info);
    void deviceOffline(const DeviceInfo &info);

private:
    QHash<QString,DeviceInfo> m_devices;
};

#endif // DEVICEMANAGER_H
