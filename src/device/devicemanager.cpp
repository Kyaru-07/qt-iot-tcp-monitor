#include "devicemanager.h"

DeviceManager::DeviceManager(QObject *parent)
    :QObject(parent)
{

}

const DeviceInfo *DeviceManager::device(const QString &deviceId) const{
    const auto it=m_devices.constFind(deviceId);
    return it==m_devices.constEnd()?nullptr:&it.value();
}

int DeviceManager::onlineCount() const{
    int count=0;
    for(const DeviceInfo &info:m_devices){
        if(info.online)
            ++count;
    }
    return count;
}

void DeviceManager::onMessage(const proto::Message &m,const QString &peer){
    if(m.deviceId.isEmpty())
        return;
    const qint64 now=proto::nowMs();
    const bool isNew=!m_devices.contains(m.deviceId);

    DeviceInfo info=m_devices.value(m.deviceId);
    info.deviceId=m.deviceId;
    info.peer=peer;
    info.online=true;
    info.lastSeen=now;
    ++info.messageCount;

    switch(m.type){
    case proto::Type::Register:
        info.name = m.payload.value(QStringLiteral("name")).toString(info.name);
        info.firmware = m.payload.value(QStringLiteral("firmware")).toString(info.firmware);
        info.intervalMs = m.payload.value(QStringLiteral("interval_ms")).toInt(info.intervalMs);
        if (isNew)
            info.registeredAt = now;
        break;

    case proto::Type::Telemetry:
        info.temperature = m.payload.value(QStringLiteral("temperature")).toDouble(info.temperature);
        info.humidity = m.payload.value(QStringLiteral("humidity")).toDouble(info.humidity);
        info.voltage = m.payload.value(QStringLiteral("voltage")).toDouble(info.voltage);
        info.hasTelemetry = true;
        info.telemetryAt = now;
        break;

    default:
        break;

    }

    m_devices.insert(m.deviceId,info);
    if(isNew)
        emit deviceAdded(info);
    else
        emit deviceUpdated(info);
}

void DeviceManager::onClientDisconnected(const QString &peer,const QString &deviceId){
    Q_UNUSED(peer);
    if(deviceId.isEmpty())
        return;
    auto it=m_devices.find(deviceId);
    if(it==m_devices.end())
        return;
    if(!it->online)
        return;
    it->online=false;
    emit deviceOffline(*it);
    emit deviceUpdated(*it);

}
