#ifndef TCPSERVER_H
#define TCPSERVER_H

#include <QObject>
#include <QHash>
#include <QStringList>
#include <QTcpServer>

#include "core/protocol.h"

class QTcpSocket;

class TcpServer : public QObject
{
    Q_OBJECT
public:
    explicit TcpServer(QObject *parent = nullptr);

    bool start(quint16 port,QString *error=nullptr);
    void stop();
    bool isListening() const;
    quint16 port() const;
    int clientCount() const{
        return m_sockets.size();
    }
    bool sendTo(const QString &deviceId,const proto::Message &m);
    QStringList onlineIds() const{
        return m_sockets.keys();
    }

signals:
    void messageReceived(const proto::Message &m,const QString &peer,const QByteArray &raw);
    void protocolError(const QString &peer,const QString &reason,const QByteArray &raw);
    void clientConnected(const QString &peer);
    void clientDisconnected(const QString &peer,const QString &deviceId);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();

private:
    QTcpServer *m_server=nullptr;
    QHash<QTcpSocket *,QByteArray> m_buffers;
    QHash<QTcpSocket *,bool> m_discarding;   // 超长帧后进入丢弃状态，直到下一个 '\n'
    QHash<QString,QTcpSocket *> m_sockets;
    QHash<QTcpSocket *,QString> m_ids;

    static QString peerOf(QTcpSocket *s);
    void bindDevice(QTcpSocket *s,const QString &deviceId);
};



#endif // TCPSERVER_H
