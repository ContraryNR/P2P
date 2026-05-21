#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QThread>
#include <QInputDialog>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QMessageBox>
#include <QLineEdit>
#include <QRandomGenerator>
#include "dcworker.h"
#include "networker.h"
#include "tunloader.h"
#include "tunmanager.h"
#include "tunworker.h"
#include "ui_mainwindow.h"

#define NET 0
#define DC 1
#define TUN 2

bool inline checkIPv4(const QString & ipStr)
{
    if(ipStr.isEmpty())
        return false;
    QHostAddress ip;
    if(ip.setAddress(ipStr)&&ip.protocol()==QAbstractSocket::IPv4Protocol)
        return true;
    else
        return false;
}

class tunConfig{
public:
    QString ip;int len;
    tunConfig():ip(),len(0){}
    tunConfig(const QString& IP,int LEN):ip(IP),len(LEN){}
    tunConfig(const tunConfig& oldOne):ip(oldOne.ip),len(oldOne.len){}
    bool isValid(){return checkIPv4(ip)&&(len>0)&&(len<32);}
};

class netConfig{
public:
    QString ip;int port;
    netConfig():ip(),port(0){}
    netConfig(const QString& IP,int PORT):ip(IP),port(PORT){}
    netConfig(const netConfig& oldOne):ip(oldOne.ip),port(oldOne.port){}
    bool isValid(){return checkIPv4(ip)&&(port>0&&port<65535);}
};

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public://worker
    networker* netWorker{NULL};
    dcworker* dcWorker{NULL};
    tunworker* tunWorker{NULL};
    tunloader* tunLoader{NULL};
    tunmanager* tunManager{NULL};
    QThread* trd[3]{NULL};

public:
    WINTUN_ADAPTER_HANDLE adapter{NULL};
    WINTUN_SESSION_HANDLE session{NULL};

public:
    bool isOfferER;
    netConfig currentNetConf;
    tunConfig currentTunConf;

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();;
    void initialUI();
    int requestDialog(const QString&,const QString&,const QString&,const QString&);
    void releaseResources();

public:
    tunConfig getTunConfigFromUI();
    netConfig getServerNetConfigFromUI();
    netConfig getClientNetConfigFromUI();

public:
    void closeEvent(QCloseEvent*);

public:
    void initialNetWorker();void startNetWorker();
    void initialDcWorker();void startDcWorker();void shutDcWorker();
    void initialTun();void getTun();void startTunWorker();

public slots:
    void updateSpeedText(const floodSpeed&);
    void goSendMsg();

private:
    Ui::MainWindow *ui;

signals:
    void initialTcpServer(const QString&,int);
    void initialTcpClient(const QString&,int);
    void goSendMessage(const QString&);
    void startVPN();
};

#endif // MAINWINDOW_H
