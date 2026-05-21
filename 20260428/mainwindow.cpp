#include "mainwindow.h"
#include "./ui_mainwindow.h"

    MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    initialUI();
    initialNetWorker();
    initialTun();
    connect(ui->btnShut,&QPushButton::clicked,this,[this](){
        tunWorker->sessionRunning=false;ui->btnShut->setEnabled(false);
    });
    connect(ui->btnStart,&QPushButton::clicked,this,[this](){
        currentNetConf=isOfferER?getClientNetConfigFromUI():getServerNetConfigFromUI();
        currentTunConf=getTunConfigFromUI();
        if(currentNetConf.isValid()&&currentTunConf.isValid())
        {
            startNetWorker();
            ui->btnStart->setEnabled(false);
        }
        else
        {
            ui->stateMsg->appendPlainText("配置信息不合法");
            ui->btnStart->setEnabled(true);
        }
    });
}
MainWindow::~MainWindow(){
    delete ui;
}
void MainWindow::startNetWorker()
{
    if(isOfferER)
    {
        ui->stateMsg->appendPlainText(QString("TcpSocket向%1:%2发起连接").arg(currentNetConf.ip).arg(currentNetConf.port));
        QMetaObject::invokeMethod(netWorker,"startTcpClient",Qt::QueuedConnection,Q_ARG(const QString&,currentNetConf.ip),Q_ARG(int,currentNetConf.port));
    }
    else
    {
        QMetaObject::invokeMethod(netWorker,"startTcpServer",Qt::QueuedConnection,Q_ARG(const QString&,currentNetConf.ip),Q_ARG(int,currentNetConf.port));
        ui->stateMsg->appendPlainText(QString("TcpServer监听在%1:%2").arg(currentNetConf.ip).arg(currentNetConf.port));
    }
    ui->btnPause->setEnabled(true);
}
void MainWindow::initialNetWorker()
{
    (netWorker=new networker)->moveToThread(trd[NET]=new QThread);trd[NET]->start();
    connect(netWorker,&networker::informTcpOK,this,[this](){
        ui->stateMsg->appendPlainText("Tcp连接建立");
        if(isOfferER)
            ui->btnPause->setEnabled(false);
        initialDcWorker();
        startDcWorker();
    });
    if(isOfferER)
        connect(ui->btnPause,&QPushButton::clicked,this,[this](){
            ui->btnPause->setEnabled(false);
            ui->stateMsg->appendPlainText("tcpClient放弃连接尝试");
            QMetaObject::invokeMethod(netWorker,"pauseTcpClient",Qt::QueuedConnection);
            ui->btnStart->setEnabled(true);
        });
    else
        connect(ui->btnPause,&QPushButton::clicked,this,[this](){
            ui->btnPause->setEnabled(false);
            ui->stateMsg->appendPlainText("tcpServer停止监听");
            QMetaObject::invokeMethod(netWorker,"pauseTcpServer",Qt::QueuedConnection);
            ui->btnStart->setEnabled(true);
        });
}
void MainWindow::startDcWorker()
{
    QMetaObject::invokeMethod(dcWorker,"createDc",Qt::QueuedConnection);
}
void MainWindow::initialDcWorker()
{
    (dcWorker=new dcworker(isOfferER))->moveToThread(trd[DC]=new QThread);trd[DC]->start();
    connect(dcWorker,&dcworker::sendSdp,netWorker,&networker::sendByteArray);
    connect(dcWorker,&dcworker::sendCandidate,netWorker,&networker::sendByteArray);
    connect(netWorker,&networker::transferSdp,dcWorker,&dcworker::setRemoteSdp);
    connect(netWorker,&networker::transferCandidate,dcWorker,&dcworker::receiveCandidate);
    connect(dcWorker,&dcworker::informDcState,this,[this](int dcState){
        if(dcState)
        {
            ui->stateMsg->appendPlainText("DataChannel(P2P)连接建立");
            QMetaObject::invokeMethod(netWorker,"disConnect",Qt::QueuedConnection);
            ui->stateMsg->appendPlainText("TCP连接已释放");
            getTun();
        }
        else
        {
            ui->stateMsg->appendPlainText("DataChannel(P2P)连接已断开");
            tunWorker->sessionRunning=false;
        }
    });
}
void MainWindow::shutDcWorker()
{
    if(dcWorker)
    {
        disconnect(dcWorker,nullptr,netWorker,nullptr);
        disconnect(netWorker,nullptr,dcWorker,nullptr);
        disconnect(dcWorker,nullptr,this,nullptr);
        dcWorker->deleteLater();
        dcWorker=nullptr;
    }
    if (trd[DC])
    {
        trd[DC]->quit();
        trd[DC]->wait();
        delete trd[DC];
        trd[DC] = nullptr;
    }
    ui->stateMsg->appendPlainText("DcWorker销毁");
}
void MainWindow::initialTun()
{
    tunLoader=new tunloader;
    if(!tunLoader->load())
        ui->stateMsg->appendPlainText("WinTun初始化失败");
    else
    {
        tunManager=new tunmanager(tunLoader);
        (tunWorker=new tunworker(tunLoader))->moveToThread(trd[TUN]=new QThread);trd[TUN]->start();
        connect(tunWorker,&tunworker::transferMsg,ui->dcMsg,&QPlainTextEdit::appendPlainText);
        connect(tunWorker,&tunworker::transferSpeed,this,&MainWindow::updateSpeedText);
        connect(tunWorker, &tunworker::sessionFloodFinish, this, [this](){
            ui->btnSend->setEnabled(false);
            disconnect(ui->btnSend,nullptr,this,nullptr);
            disconnect(ui->sendingMsg,nullptr,this,nullptr);
            shutDcWorker();
            tunManager->shutTun(session,adapter);
            session=nullptr;adapter=nullptr;
            updateSpeedText(floodSpeed(0,0));
            if(isOfferER)
                ui->btnStart->setEnabled(true);
            ui->btnShut->setEnabled(false);
            ui->stateMsg->appendPlainText("组网已关闭");
        });
    }
}
void MainWindow::getTun()
{
    adapter = tunManager->initialAdapter(currentTunConf.ip,currentTunConf.len,isOfferER ? L"QNetLink_virtualAdapter_offerER" : L"QNetLink_virtualAdapter_answerER");
    if(session = tunManager->getSession(adapter))
    {
        QTimer::singleShot(2000,[this](){
            if(dcWorker)
                QMetaObject::invokeMethod(dcWorker,"sendMsg",Qt::QueuedConnection,
            Q_ARG(const QString&,QString("发信方虚拟网卡信息\n地址为=>%1\n网络位长度为=>%2").arg(currentTunConf.ip).arg(currentTunConf.len)));
        });
        startTunWorker();
        connect(ui->btnSend,&QPushButton::clicked,this,&MainWindow::goSendMsg);
        connect(ui->sendingMsg,&QLineEdit::returnPressed,this,&MainWindow::goSendMsg);
        ui->btnSend->setEnabled(true);ui->btnStart->setEnabled(false);ui->btnShut->setEnabled(true);
        ui->stateMsg->appendPlainText("组网开启");
    }
    else
    {
        ui->stateMsg->appendPlainText("VirtualAdapter初始化失败(请检查是否为管理员身份运行)");
        shutDcWorker();
    }
}
void MainWindow::startTunWorker()
{
    tunWorker->sessionRunning=true;
    QMetaObject::invokeMethod(tunWorker,"startSessionFlood",Qt::QueuedConnection,Q_ARG(void*,(void*)session),Q_ARG(void*,(void*)dcWorker));
}
void MainWindow::initialUI()
{
    if(isOfferER=requestDialog("运行模式(身份)选择","请选择运行模式","OfferER","AnswerER"))
    {
        ui->listenIP->setEnabled(false);
        ui->listenPort->setEnabled(false);
        ui->runningMode->setText("RunningMode/OfferER");
        ui->btnStart->setText("开启组网");
        ui->btnPause->setText("中止连接请求");
        ui->targetIP->setText(QString("127.0.0.1"));
        ui->targetPort->setValue(2345);
    }
    else
    {
        ui->targetIP->setEnabled(false);
        ui->targetPort->setEnabled(false);
        ui->runningMode->setText("RunningMode/AnswerER");
        ui->btnStart->setText("开启监听");
        ui->btnPause->setText("暂停监听");
        for(const QHostAddress& addr:QNetworkInterface::allAddresses())
            if (addr.protocol() == QAbstractSocket::IPv4Protocol)
                ui->listenIP->addItem(addr.toString());
        int index=ui->listenIP->findText("127.0.0.1");
        ui->listenIP->setCurrentIndex(index>=0?index:0);
        ui->listenPort->setValue(2345);
    }
    ui->adapterIP->setText(QString("10.0.0.%1").arg(QRandomGenerator::global()->bounded(1,255)));
    ui->networkLen->setValue(8);
    for(QPushButton* button:findChildren<QPushButton*>())
        button->setEnabled(false);
    ui->btnStart->setEnabled(true);
    ui->cleanMessage->setEnabled(true);
    ui->cleanState->setEnabled(true);
    connect(ui->cleanMessage,&QPushButton::clicked,ui->dcMsg,&QPlainTextEdit::clear);
    connect(ui->cleanState,&QPushButton::clicked,ui->stateMsg,&QPlainTextEdit::clear);
}
void MainWindow::updateSpeedText(const floodSpeed& fs)
{
    int in=fs.internal;int out=fs.external;
    if(in/1024<=1)
        ui->internalSpeed->setText(QString("入站流速->%1b/s").arg(in));
    else if((in/=1024)/1024<=1)
        ui->internalSpeed->setText(QString("入站流速->%1kb/s").arg(in));
    else if(in/=1024)
        ui->internalSpeed->setText(QString("入站流速->%1mb/s").arg(in));
    if(out/1024<=1)
        ui->externalSpeed->setText(QString("出站流速->%1b/s").arg(out));
    else if((out/=1024)/1024<=1)
        ui->externalSpeed->setText(QString("出站流速->%1kb/s").arg(out));
    else if(out/=1024)
        ui->externalSpeed->setText(QString("出站流速->%1mb/s").arg(out));
}

void MainWindow::goSendMsg()
{
    QString msg=ui->sendingMsg->text();
    if(!msg.isEmpty())
    {
        QMetaObject::invokeMethod(dcWorker,"sendMsg",Qt::QueuedConnection,Q_ARG(const QString&,msg));
        ui->dcMsg->appendPlainText(QString("本机发信:")+msg);
        ui->sendingMsg->clear();
    }
}
int MainWindow::requestDialog(const QString& title,const QString& text,const QString& btnText1,const QString& btnText0)
{
    QMessageBox msgBox(this);
    msgBox.setWindowTitle(title);
    msgBox.setText(text);
    msgBox.setIcon(QMessageBox::Question);
    QPushButton* button1 = msgBox.addButton(btnText1, QMessageBox::ActionRole);
    QPushButton* button0 = msgBox.addButton(btnText0, QMessageBox::ActionRole);
    msgBox.setDefaultButton(button1);msgBox.exec();
    return (QPushButton*)(msgBox.clickedButton()) == button1?1:0;
}

void MainWindow::releaseResources()
{
    if(tunWorker)
    {
        delete(tunWorker);
        tunWorker=nullptr;
    }
    if(netWorker)
    {
        netWorker->deleteLater();
        netWorker=nullptr;
    }
    for(QThread* thread:trd)
        if(thread)
        {
            thread->quit();
            thread->wait();
            delete(thread);
            thread=nullptr;
        }
}

tunConfig MainWindow::getTunConfigFromUI()
{return tunConfig(ui->adapterIP->text(),ui->networkLen->value());}

netConfig MainWindow::getServerNetConfigFromUI()
{return netConfig(ui->listenIP->currentText(),ui->listenPort->value());}

netConfig MainWindow::getClientNetConfigFromUI()
{return netConfig(ui->targetIP->text(),ui->targetPort->value());}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if(!dcWorker)
    {
        close();
        releaseResources();
    }
    else
    {
        setWindowFlags(windowFlags() & ~Qt::WindowCloseButtonHint);
        statusBar()->showMessage("请等待资源自动释放完毕=>窗口自动关闭");
        event->ignore();
        tunWorker->sessionRunning=false;
        QTimer* waitTimer=new QTimer(this);
        waitTimer->setInterval(500);
        connect(waitTimer,&QTimer::timeout,this,[this,waitTimer](){
            if(!dcWorker)
            {
                releaseResources();
                close();
                waitTimer->stop();
                waitTimer->deleteLater();
            }
        });
        waitTimer->start();
    }
}
