#include "tcpserver.h"

#include <QHostAddress>
#include <QTcpSocket>

namespace{
constexpr int kMaxLineBytes=proto::kMaxFrameBytes;
}

TcpServer::TcpServer(QObject *parent)
    : QObject{parent}
    ,m_server(new QTcpServer(this))
{
    connect(m_server,&QTcpServer::newConnection,this,&TcpServer::onNewConnection);
}

QString TcpServer::peerOf(QTcpSocket *s){
    return QStringLiteral("%1:%2")
        .arg(s->peerAddress().toString().remove(QLatin1String("::ffff:")))
        .arg(s->peerPort());
}

bool TcpServer::start(quint16 port,QString *error){
    if(m_server->isListening())
        return true;
    if(!m_server->listen(QHostAddress::Any,port)){
        if(error)
            *error=m_server->errorString();
        return false;
    }
    return true;
}

void TcpServer::stop(){
    const auto sockets=m_sockets.values();
    for(QTcpSocket *s:sockets){
        s->disconnect(this);
        s->abort();
        s->deleteLater();
    }
    m_sockets.clear();
    m_buffers.clear();
    m_discarding.clear();
    m_ids.clear();
    m_server->close();
}

bool TcpServer::isListening() const{
    return m_server->isListening();
}

quint16 TcpServer::port() const{
    return m_server->serverPort();
}

void TcpServer::onNewConnection(){
    while(m_server->hasPendingConnections()){
        QTcpSocket *s=m_server->nextPendingConnection();
        connect(s,&QTcpSocket::readyRead,this,&TcpServer::onReadyRead);
        connect(s,&QTcpSocket::disconnected,this,&TcpServer::onDisconnected);
        m_buffers.insert(s,QByteArray());
        emit clientConnected(peerOf(s));
    }
}

void TcpServer::bindDevice(QTcpSocket *s,const QString &deviceId){
    const QString old=m_ids.value(s);
    if(old==deviceId)
        return;
    if(!old.isEmpty())
        m_ids.remove(s);
    if(QTcpSocket *prev=m_sockets.value(deviceId,nullptr)){
        if(prev!=s){
            m_sockets.remove(deviceId);
            prev->disconnect(this);
            prev->abort();
            prev->deleteLater();
            m_buffers.remove(prev);
            m_ids.remove(prev);
        }
    }
    m_sockets.insert(deviceId,s);
    m_ids.insert(s,deviceId);
}

void TcpServer::onReadyRead(){
    auto *s=qobject_cast<QTcpSocket *>(sender());
    if(!s)
        return;
    QByteArray &buf=m_buffers[s];
    buf.append(s->readAll());

    // 正在丢弃一条超长帧：跳到它的 '\n' 为止，期间的数据全部不要
    if(m_discarding.value(s,false)){
        const qsizetype nl=buf.indexOf('\n');
        if(nl<0){
            buf.clear();
            return;
        }
        buf.remove(0,nl+1);
        m_discarding.remove(s);
    }

    qsizetype idx=-1;
    while((idx=buf.indexOf('\n'))>=0){
        QByteArray line=buf.left(idx);
        buf.remove(0,idx+1);
        if(line.endsWith('\r'))
            line.chop(1);
        if(line.trimmed().isEmpty())
            continue;
        if(line.size()>kMaxLineBytes){
            emit protocolError(peerOf(s),QStringLiteral("单条报文超长"),line.left(128));
            continue;
        }
        proto::Message m;
        QString err;
        if (!proto::decode(line, m, &err)) {
            emit protocolError(peerOf(s), err, line.left(512));
            continue;
        }

        bindDevice(s, m.deviceId);
        emit messageReceived(m,peerOf(s),line);
    }

    // 还没见到换行的半包已经超过上限：整帧丢弃，进入丢弃状态直到下一个 '\n'
    if(buf.size()>kMaxLineBytes){
        emit protocolError(peerOf(s),QStringLiteral("单条报文超长（未见换行）"),buf.left(128));
        buf.clear();
        m_discarding.insert(s,true);
    }
}

void TcpServer::onDisconnected(){
    auto *s=qobject_cast<QTcpSocket *>(sender());
    if(!s)
        return;
    const QString id=m_ids.take(s);
    const QString peer=peerOf(s);
    m_buffers.remove(s);
    m_discarding.remove(s);
    if(!id.isEmpty()&&m_sockets.value(id)==s)
        m_sockets.remove(id);
    s->deleteLater();
    emit clientDisconnected(peer,id);
}

bool TcpServer::sendTo(const QString &deviceId,const proto::Message &m){
    QTcpSocket *s=m_sockets.value(deviceId,nullptr);
    if(!s||s->state()!=QAbstractSocket::ConnectedState)
        return false;
    s->write(proto::encode(m));
    s->flush();
    return true;
}
