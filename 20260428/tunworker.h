#ifndef TUNWORKER_H
#define TUNWORKER_H
#include <QObject>
#include <QTimer>
#include <QCoreApplication>
#include <QPointer>
#include "tunloader.h"
#include "rtc/rtc.hpp"
#include "dcworker.h"

class floodSpeed{
public:
    int internal=0;
    int external=0;
    floodSpeed(int in,int out):internal(in),external(out){}
};

class tunworker: public QObject {
    Q_OBJECT

public:
    QTimer* sendSpeedTimer{NULL};
    tunloader* functionLoader{NULL};
    tunworker(tunloader* loader):functionLoader(loader){}
    int internalFlood[2]{0},externalFlood[2]{0},offset=0;
    std::atomic<bool> sessionRunning=false;
signals:
    void transferSpeed(const floodSpeed&);
    void transferMsg(const QString&);
    void sessionFloodFinish();
public slots:
    void startSessionFlood(void* voidSession,void* voidDcWorker)
    {
        WINTUN_SESSION_HANDLE session=(WINTUN_SESSION_HANDLE)voidSession;
        QPointer<dcworker> dcWorker((dcworker*)voidDcWorker);
        if(!sendSpeedTimer)
        {
            sendSpeedTimer=new QTimer(this);
            sendSpeedTimer->setInterval(1000);
            connect(sendSpeedTimer,&QTimer::timeout,[this](){
                offset=!offset;
                emit transferSpeed(floodSpeed(*(internalFlood+!offset),*(externalFlood+!offset)));
                *(externalFlood+!offset)=*(internalFlood+!offset)=0;
            });
        }
        sendSpeedTimer->start();
        dcWorker->dc->onMessage([session,dcWorker,this](std::variant<rtc::binary, rtc::string> message) {
            if (!dcWorker
                ||
                !(sessionRunning.load(std::memory_order_relaxed))
                ||
                (!dcWorker->dcValid.load(std::memory_order_relaxed)))
                return;
            dcWorker->peerAlive.store(true, std::memory_order_relaxed);
            if (std::holds_alternative<std::string>(message))
            {
                QString msg=QString::fromStdString(std::get<std::string>(message));
                if(msg!=QString("hb"))
                    emit transferMsg(QString("对方来信:")+msg);
            }
            else
            {
                rtc::binary data = std::get<rtc::binary>(message);
                if (data.size() == 0) return;
                *(internalFlood+offset)+=data.size();
                BYTE* packet = functionLoader->AllocateSendPacket(session, static_cast<DWORD>(data.size()));
                if (packet) {
                    std::memcpy(packet, data.data(), data.size());
                    functionLoader->SendPacket(session, packet);
                } else
                    qDebug() << "Wintun Write Buffer Full!";
            }
        });
        HANDLE readEvent = functionLoader->GetReadWaitEvent(session);
        while (sessionRunning.load(std::memory_order_relaxed)&&dcWorker&&dcWorker->dcValid.load(std::memory_order_relaxed)){
            if (WaitForSingleObject(readEvent, 100) == WAIT_TIMEOUT)
            {
                QCoreApplication::processEvents();
                continue;
            }
            DWORD packetSize = 0;
            BYTE* packet = functionLoader->ReceivePacket(session, &packetSize);
            while (dcWorker&&(dcWorker->dcValid.load(std::memory_order_relaxed))&&sessionRunning.load(std::memory_order_relaxed)&&packet)
            {
                try {
                    dcWorker->dc->send(reinterpret_cast<const rtc::byte*>(packet), packetSize);
                } catch (const std::exception& e) {
                    qWarning() << "dc send failed:" << e.what();
                    break;
                }
                *(externalFlood+offset)+=packetSize;
                functionLoader->ReleaseReceivePacket(session, packet);
                packet = functionLoader->ReceivePacket(session, &packetSize);
            }
        }
        sendSpeedTimer->stop();
        emit sessionFloodFinish();
    }
};
#endif // TUNWORKER_H
