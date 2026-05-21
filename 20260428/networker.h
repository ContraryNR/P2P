#ifndef NETWORKER_H
#define NETWORKER_H

#include <QObject>
#include <QTcpSocket>
#include <QTcpServer>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>

class networker : public QObject
{
    Q_OBJECT
public:
    QTcpSocket* socket{NULL};
    QTcpServer* server{NULL};
    QByteArray msg;
public slots:
    void onReadyRead()
    {
        msg += socket->readAll();
        while (msg.contains('\n'))
        {
            int index = msg.indexOf('\n');
            QByteArray oneMsg = msg.left(index);
            msg.remove(0, index + 1);
            QJsonDocument doc;
            if ((doc= QJsonDocument::fromJson(oneMsg)).isObject())
            {
                QJsonObject obj = doc.object();
                QString type = obj["type"].toString();
                if (type == "sdp")
                    emit transferSdp(obj["sdp"].toString(),obj["identity"].toString());
                else if (type == "candidate")
                    emit transferCandidate(obj["candidateItem"].toString(),obj["candidateMid"].toString());
            }
        }
    }
    void disConnect(){
        if(socket&&(socket->state()==QAbstractSocket::ConnectedState))
            socket->disconnectFromHost();
    }
    void pauseTcpServer(){
        if(server->isListening())
            server->close();
        if (socket)
        {
            socket->abort();
            delete(socket);
            socket = nullptr;
        }
    }
    void pauseTcpClient(){
        if (socket)
        {
            socket->abort();
            delete(socket);
            socket = nullptr;
        }
    }
    void startTcpServer(const QString& ip,int port){
        if(!server)
        {
            server=new QTcpServer(this);
            connect(server,&QTcpServer::newConnection,[this](){
                if (socket)
                {
                    socket->abort();
                    delete(socket);
                }
                socket=server->nextPendingConnection();
                emit informTcpOK();
                connect(socket,&QTcpSocket::readyRead,this,&networker::onReadyRead);
                connect(socket,&QTcpSocket::disconnected,[this](){
                    socket->deleteLater();
                    socket=0;
                });
            });
        }
        if(server->isListening())
            server->close();
        server->listen(QHostAddress(ip),port);
    }
    void startTcpClient(const QString& ip,int port){
        if (socket)
        {
            socket->abort();
            delete(socket);
            socket = nullptr;
        }
        if(!socket)
        {
            socket=new QTcpSocket;
            connect(socket,&QTcpSocket::connected,[ip,port,this](){
                emit informTcpOK();
                connect(socket,&QTcpSocket::readyRead,this,&networker::onReadyRead);
                connect(socket,&QTcpSocket::disconnected,[this](){
                    socket->deleteLater();
                    socket=0;
                });
            });
        }
        socket->connectToHost(ip,port);
    }
    void sendByteArray(const QByteArray& Message){
        if(socket&&(socket->state()==QAbstractSocket::ConnectedState))
            socket->write(Message+'\n');
    }
signals:
    void transferSdp(const QString&,const QString&);
    void transferCandidate(const QString&,const QString&);
    void informTcpOK();
};

#endif // NETWORKER_H
