#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    return a.exec();
}
// auto currentState = pc->signalingState();
// if (sdpType == "answer" && currentState == rtc::PeerConnection::SignalingState::Stable)
//     return;
// if (sdpType == "offer" && currentState != rtc::PeerConnection::SignalingState::Stable)
//     return;
// rtc::Description description=rtc::Description(sdp.toStdString(),((sdpType == "offer") ?rtc::Description::Type::Offer: rtc::Description::Type::Answer));
// pc->setRemoteDescription(description);
// if(description.type()==rtc::Description::Type::Offer)
//     pc->setLocalDescription();
