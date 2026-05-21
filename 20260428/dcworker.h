#ifndef DCWORKER_H
#define DCWORKER_H

#include <QObject>
#include <QDebug>
#include <QTimer>
#include <string>
#include <variant>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#include "rtc/rtc.hpp"

class dcworker : public QObject
{
    Q_OBJECT
public:
    std::shared_ptr<rtc::PeerConnection> pc{NULL};
    std::shared_ptr<rtc::DataChannel> dc{NULL};
    QTimer* sendTimer{NULL},*detectTimer{NULL};
    bool isOfferER;
    std::atomic<bool> peerAlive{false},dcValid{false};
    dcworker(bool identity):isOfferER(identity){}
    ~dcworker()
    {
        shutTimer();
        resetCallBack();
        if(dc)
        {
            dc->close();
            dc.reset();
        }
        if(pc)
        {
            pc->close();
            pc.reset();
        }
    }
public slots:
    void shutTimer()
    {
        if(sendTimer)sendTimer->stop();
        if(detectTimer)detectTimer->stop();
    }
    void resetCallBack()
    {
        if(dc)
        {
            dc->onMessage(nullptr);
            dc->onOpen(nullptr);
            dc->onClosed(nullptr);
        }
    }
    void createDc()
    {
        rtc::Configuration config;
        config.iceServers.emplace_back("stun:stun.l.google.com:19302");
        pc= std::make_shared<rtc::PeerConnection>(config);
        pc->onLocalDescription([this](rtc::Description sdp) {
            QJsonObject sdpJson;
            sdpJson["type"]="sdp";
            sdpJson["identity"]=isOfferER?"offer":"answer";
            sdpJson["sdp"]=QString::fromStdString(std::string(sdp));
            emit sendSdp(QJsonDocument(sdpJson).toJson(QJsonDocument::Compact));
        });
        pc->onLocalCandidate([this](rtc::Candidate candidate) {
            QJsonObject candidateJson;
            candidateJson["type"]="candidate";
            candidateJson["candidateItem"]=QString::fromStdString(std::string(candidate));
            candidateJson["candidateMid"]=QString::fromStdString(candidate.mid());
            emit sendCandidate(QJsonDocument(candidateJson).toJson(QJsonDocument::Compact));
        });
        if(isOfferER)
        {
            dc=pc->createDataChannel("P2PConnection");
            dc->onOpen([this](){
                emit informDcState(1);
                QMetaObject::invokeMethod(this,"vade",Qt::QueuedConnection);
                dcValid=true;
                dc->onMessage([this](std::variant<rtc::binary, rtc::string> message){
                    peerAlive=true;});
                dc->onClosed([this](){
                    QMetaObject::invokeMethod(this,"shutTimer",Qt::QueuedConnection);
                    QMetaObject::invokeMethod(this,"resetCallBack",Qt::QueuedConnection);
                    dcValid=false;
                });
            });
        }
        else
        {
            pc->onDataChannel([this](std::shared_ptr<rtc::DataChannel> incoming) {
                dc=incoming;
                dc->onOpen([this](){
                    emit informDcState(1);
                    QMetaObject::invokeMethod(this,"vade",Qt::QueuedConnection);
                    dcValid=true;
                    dc->onMessage([this](std::variant<rtc::binary, rtc::string> message){
                        peerAlive=true;});
                    dc->onClosed([this](){
                        QMetaObject::invokeMethod(this,"shutTimer",Qt::QueuedConnection);
                        QMetaObject::invokeMethod(this,"resetCallBack",Qt::QueuedConnection);
                        dcValid=false;
                    });
                });
            });
        }
    }
    void setRemoteSdp(const QString& sdp,const QString& sdpType) {
        if (pc && !sdp.isEmpty())
        {
            auto currentState = pc->signalingState();
            if(//下面的判断逻辑没问题 但是实际运行时要求有一张能联网的网卡才能正常建成dc 可能和stunServer有关
                (//offerER初始生成localSdp[并自行发送][并等待setRemoteSdp]=>state=1(OfferER-HaveLocalOffer)
                    sdpType == "answer" && currentState == rtc::PeerConnection::SignalingState::HaveLocalOffer
                    )
                ||
                (//answerER初始无操作[等待setRemoteSdp]=>state=0(AnswerER-Stable)
                    sdpType == "offer" && currentState == rtc::PeerConnection::SignalingState::Stable
                    )
                )
            {
                rtc::Description description=rtc::Description(sdp.toStdString(),((sdpType == "offer") ?rtc::Description::Type::Offer:rtc::Description::Type::Answer));
                pc->setRemoteDescription(description);
                if(description.type()==rtc::Description::Type::Offer)
                    pc->setLocalDescription();
            }
        }
    }
    void receiveCandidate(const QString &sdp, const QString &mediaType){
        if(pc&&!sdp.isNull()&&!mediaType.isNull())
            pc->addRemoteCandidate(rtc::Candidate(sdp.toStdString(), mediaType.toStdString()));
    };
    void sendMsg(const QString& Msg)
    {
        if (!dc || !dc->isOpen()) return;
        try
        {
            dc->send(Msg.toStdString());
        } catch (const std::exception& e) {
            qWarning() << "dc send failed:" << e.what();
            dcValid = false;
        }
    }
    void vade()
    {
        if(dc&&dc->isOpen())
        {
            sendTimer=new QTimer(this);
            sendTimer->setInterval(1500);
            connect(sendTimer,&QTimer::timeout,[this](){
                sendMsg("hb");
            });
            sendTimer->start();
            detectTimer=new QTimer(this);
            detectTimer->setInterval(3000);
            connect(detectTimer,&QTimer::timeout,[this](){
                if(!peerAlive)
                {
                    dcValid=false;
                    dc->onMessage(nullptr);
                    emit informDcState(0);
                    shutTimer();
                }
                else
                    peerAlive=false;
            });
            detectTimer->start();
        }
    }
signals:
    void sendSdp(const QByteArray&);
    void sendCandidate(const QByteArray&);
    void transferMsg(const QString&);
    void informDcState(int);
};
#endif
