#include "network.h"
#include <QNetworkDatagram>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
using namespace MyProtocol;

MyProtocolManager::MyProtocolManager(TelemetryModel &model,QObject *parent)
    :QObject(parent),model_(model) {
    clock_.start(); pollTimer_.setInterval(100);
    connect(&socket_,&QUdpSocket::readyRead,this,&MyProtocolManager::read);
    connect(&pollTimer_,&QTimer::timeout,this,&MyProtocolManager::poll);
    connect(&link_,&LinkMonitor::linkStateChanged,this,[this](LinkState state){
        log(state==LinkState::Lost?"error":state==LinkState::Degraded?"warn":"link",linkName(state));
        if(state==LinkState::Lost) {
            validator_.reset(); hasSequence_=false;
            tracker_.cancel(QStringLiteral("Связь потеряна во время ожидания ACK; результат неизвестен"));
        }
        if(state==LinkState::Normal) log("connected",QStringLiteral("Связь восстановлена"));
        emit stateChanged();
    });
    connect(&flight_,&FlightStateMachine::modeChanged,this,[this](FlightMode mode){
        log(mode==FlightMode::Fault?"error":"mode",modeName(mode)); emit stateChanged();
    });
    connect(&flight_,&FlightStateMachine::transitionRejected,this,[this](FlightMode,FlightMode,const QString &why){
        log("error",why); emit commandChanged(why,"error");
    });
    connect(&flight_,&FlightStateMachine::faultDetected,this,[this](const QString &why){
        takeoffAccepted_=false; tracker_.cancel(why); log("error",why); emit commandChanged(why,"error");
    });
    connect(&tracker_,&CommandTracker::transmit,this,[this](const CommandData &data,int attempt){
        sendFrame(CommandMessage,pack(data));
        const auto text=QStringLiteral("Команда %1: ожидание ACK, попытка %2/3").arg(data.command).arg(attempt);
        log("cmd",text); emit commandChanged(text,"warn"); emit stateChanged();
    });
    connect(&tracker_,&CommandTracker::completed,this,[this](bool accepted,const QString &reason){
        const auto command=tracker_.pending().command;
        if(command!=GetParameters) {
            if(!accepted) flight_.commandFailed(previous_);
            if(command==Takeoff) takeoffAccepted_=accepted;
        }
        log(accepted?"ok":"error",reason); emit commandChanged(reason,accepted?"ok":"error"); emit stateChanged();
    });
}
bool MyProtocolManager::start(quint16 port,bool fallback) {
    if(isOpen()) return true;
    if(!socket_.bind(QHostAddress::LocalHost,port,QUdpSocket::DontShareAddress)
       && (!fallback || !socket_.bind(QHostAddress::LocalHost,0,QUdpSocket::DontShareAddress))) {
        log("error",QStringLiteral("Не удалось открыть UDP: ")+socket_.errorString(),false); return false;
    }
    link_.reset(); validator_.reset(); hasSequence_=false;
    pollTimer_.start(); log("link",QStringLiteral("Открыт UDP 127.0.0.1:%1").arg(localPort()),false);
    emit portChanged(true); emit stateChanged(); return true;
}
void MyProtocolManager::stop() {
    socket_.close(); pollTimer_.stop(); link_.reset(); tracker_.cancel(QStringLiteral("UDP-канал закрыт; результат команды неизвестен"));
    log("link",QStringLiteral("UDP-канал закрыт")); emit portChanged(false); emit stateChanged();
}
FlightMode MyProtocolManager::targetMode(quint16 command) {
    switch(command) {
    case Arm:return FlightMode::Armed;
    case Takeoff:return FlightMode::Takeoff;
    case Return:return FlightMode::Return;
    case Land:return FlightMode::Land;
    case Stop:return FlightMode::Fault;
    default:return FlightMode::Idle;
    }
}
QString MyProtocolManager::commandProblem(quint16 command) const {
    if(command<Arm || command>GetParameters) return QStringLiteral("Неизвестная команда");
    if(!isOpen() || link_.state()==LinkState::Lost) return QStringLiteral("Команда отклонена: нет связи");
    if(link_.state()==LinkState::Recovering || quarantined()) return QStringLiteral("Команда отклонена: данные ещё не проверены");
    if(link_.state()==LinkState::Degraded && CommandTracker::isCritical(command)) return QStringLiteral("Критичная команда запрещена: канал деградирует");
    if(CommandTracker::isCritical(command) && !telemetryFresh()) return QStringLiteral("Критичная команда запрещена: телеметрия устарела");
    if((command==Arm || command==Takeoff) && model_.fault()) return QStringLiteral("Подготовка и взлёт запрещены: отказ датчика");
    if(waiting()) return QStringLiteral("Дождитесь ACK предыдущей команды");
    if(command!=GetParameters && !flight_.canTransition(targetMode(command)))
        return QStringLiteral("Переход %1 → %2 запрещён").arg(modeName(mode()),modeName(targetMode(command)));
    return {};
}
void MyProtocolManager::sendCommand(quint16 command,double altitude) {
    auto problem=commandProblem(command);
    if(problem.isEmpty() && command==Takeoff && (!std::isfinite(altitude)||altitude<10||altitude>500))
        problem=QStringLiteral("Целевая высота должна быть от 10 до 500 м");
    if(!problem.isEmpty()) { log("error",problem); emit commandChanged(problem,"error"); return; }
    previous_=mode();
    if(command!=GetParameters && !flight_.requestTransition(targetMode(command))) return;
    if(command==Takeoff) takeoffAccepted_=false;
    tracker_.sendCommand(command,altitude);
}
QString MyProtocolManager::peerText() const {
    return peerPort_?QStringLiteral("1 / %1:%2").arg(peer_.toString()).arg(peerPort_):QStringLiteral("—");
}
void MyProtocolManager::log(const QString &category,const QString &reason,bool known) {
    emit event(category,QStringLiteral("sysid=%1 | %2").arg(known?"1":"?",reason));
}
void MyProtocolManager::poll() {
    const bool fresh=telemetryFresh();
    if(fresh!=wasFresh_) { wasFresh_=fresh; emit stateChanged(); }
    while(!packetTimes_.isEmpty() && clock_.elapsed()-packetTimes_.head()>=1000) packetTimes_.dequeue();
    if(quarantineActive_ && !quarantined()) {
        quarantineActive_=false; invalidRun_=0; validator_.reset();
        log("link",QStringLiteral("Карантин завершён; ожидаются свежие данные")); emit stateChanged();
    }
    emit countersChanged();
}
bool MyProtocolManager::acceptSequence(quint16 seq) {
    if(!hasSequence_) { hasSequence_=true; lastSeq_=seq; return true; }
    const quint16 delta=quint16(seq-lastSeq_);
    if(delta==0 || delta>=32768) return false;
    if(delta>1) { lost_+=delta-1; log("warn",QStringLiteral("Пропущено пакетов: %1").arg(delta-1)); }
    lastSeq_=seq; return true;
}
void MyProtocolManager::badData(const QString &reason) {
    ++rejected_; log("warn",reason);
    if(++invalidRun_>=3) {
        quarantineUntil_=clock_.elapsed()+10000; quarantineActive_=true;
        log("warn",QStringLiteral("Данные недоверенные: карантин источника на 10 с")); emit stateChanged();
    }
}
void MyProtocolManager::read() {
    while(socket_.hasPendingDatagrams()) {
        const auto datagram=socket_.receiveDatagram(); ++received_;
        packetTimes_.enqueue(clock_.elapsed());
        Frame f; const auto error=decode(datagram.data(),f);
        if(!error.isEmpty()) { ++errors_; log("error",error,false); continue; }
        if(f.header.sysid!=AircraftId || (peerPort_ && linkState()!=LinkState::Lost &&
            (datagram.senderAddress()!=peer_ || datagram.senderPort()!=peerPort_))) {
            ++errors_; log("warn",QStringLiteral("Неизвестный отправитель"),false); continue;
        }
        if(f.header.msgid==TelemetryMessage) {
            Telemetry t;
            if(!unpack(f.payload,t)) { ++errors_; log("error",QStringLiteral("Неверная структура телеметрии")); continue; }
            if(!acceptSequence(f.header.seq)) { ++rejected_; log("warn",QStringLiteral("Повторный или старый seq")); continue; }
            if(quarantined()) { ++quarantinedPackets_; continue; }
            const auto reason=validator_.validate(t,QDateTime::currentMSecsSinceEpoch());
            if(!reason.isEmpty()) { badData(reason); continue; }
            invalidRun_=0;
            peer_=datagram.senderAddress(); peerPort_=datagram.senderPort();
            const bool newFault=t.sensorFault && !model_.fault();
            model_.update(t); link_.onPacketReceived();
            if(newFault) flight_.detectFault(QStringLiteral("Отказ датчика высоты"));
            else if(mode()==FlightMode::Takeoff && takeoffAccepted_ && t.mode==quint8(FlightMode::Cruise))
                flight_.requestTransition(FlightMode::Cruise);
            else if(mode()==FlightMode::Return && !waiting() && t.mode==quint8(FlightMode::Land))
                flight_.requestTransition(FlightMode::Land);
            else if(mode()==FlightMode::Land && !waiting() && t.mode==quint8(FlightMode::Idle) && t.altitude<0.05)
                flight_.requestTransition(FlightMode::Idle);
        } else if(f.header.msgid==AckMessage || f.header.msgid==ParametersMessage) {
            if(!peerPort_ || datagram.senderPort()!=peerPort_ || datagram.senderAddress()!=peer_) { ++errors_; continue; }
            if(!acceptSequence(f.header.seq)) { ++rejected_; log("warn",QStringLiteral("Повторный или старый ответ")); continue; }
            if(f.header.msgid==AckMessage) {
                Ack ack;
                if(!unpack(f.payload,ack)) { ++errors_; log("error",QStringLiteral("Неверная структура ACK")); continue; }
                if(!tracker_.onAckReceived(ack)) log("warn",QStringLiteral("Поздний или посторонний ACK проигнорирован"));
            } else {
                if(f.payload!="climb=10;max_alt=500") { ++errors_; log("warn",QStringLiteral("Неверный ответ параметров")); continue; }
                log("link",QStringLiteral("Параметры: скорость 10 м/с, высота до 500 м"));
            }
        } else { ++errors_; log("error",QStringLiteral("Неизвестный тип сообщения")); }
    }
    emit countersChanged();
}
void MyProtocolManager::sendFrame(quint8 type,const QByteArray &payload) {
    const auto bytes=encode(seq_++,StationId,type,payload);
    if(socket_.writeDatagram(bytes,peer_,peerPort_)!=bytes.size()) log("error",QStringLiteral("Ошибка отправки UDP"));
}

UavSimulator::UavSimulator(QObject *parent):QObject(parent) {
    timer_.setInterval(100); timer_.setTimerType(Qt::PreciseTimer);
    connect(&socket_,&QUdpSocket::readyRead,this,&UavSimulator::read);
    connect(&timer_,&QTimer::timeout,this,&UavSimulator::tick);
}
bool UavSimulator::start(quint16 port) {
    if(running()) return true;
    stationPort_=port;
    if(socket_.state()!=QAbstractSocket::BoundState && !socket_.bind(QHostAddress::LocalHost,0)) return false;
    motionClock_.start(); timer_.start(); emit stateChanged(); emit event(QStringLiteral("Передача MyProtocol запущена")); return true;
}
void UavSimulator::stop() {
    timer_.stop(); corrupt_=jump_=false; badCoordinates_=0;
    emit stateChanged(); emit event(QStringLiteral("Передача остановлена; состояние борта сохранено"));
}
void UavSimulator::sendFrame(quint8 type,const QByteArray &payload,bool corrupt) {
    auto b=encode(seq_++,AircraftId,type,payload);
    if(corrupt && b.size()>HeaderSize) b[HeaderSize]=char(b[HeaderSize]^1);
    socket_.writeDatagram(b,QHostAddress::LocalHost,stationPort_);
}
void UavSimulator::tick() {
    const double dt=std::min(motionClock_.restart()/1000.0,0.25);
    if(mode_==FlightMode::Return) mode_=FlightMode::Land;
    if(mode_!=FlightMode::Fault && !(holdTakeoff_ && mode_==FlightMode::Takeoff))
        altitude_+=std::clamp(target_-altitude_,-10*dt,10*dt);
    if(mode_==FlightMode::Takeoff && !holdTakeoff_ && std::abs(altitude_-target_)<0.01) mode_=FlightMode::Cruise;
    if(mode_==FlightMode::Land && altitude_<0.01) { altitude_=0; mode_=FlightMode::Idle; }
    const double phase=sent_*0.01;
    Telemetry t; t.timestamp=QDateTime::currentMSecsSinceEpoch();
    t.latitude=55.75222+0.00075*std::sin(phase); t.longitude=37.61556+0.00135*(1-std::cos(phase));
    t.altitude=altitude_; t.mode=quint8(mode_); t.sensorFault=sensorFault_;
    if(badCoordinates_>0) { t.latitude=999; --badCoordinates_; }
    if(jump_) { t.altitude+=800; jump_=false; }
    sendFrame(TelemetryMessage,pack(t),corrupt_); corrupt_=false;
    emit telemetrySent(altitude_,++sent_);
}
bool UavSimulator::execute(const CommandData &c) {
    if(c.command==GetParameters) return true;
    switch(c.command) {
    case Arm:
        if(!sensorFault_ && mode_==FlightMode::Armed) return true;
        if(sensorFault_ || mode_!=FlightMode::Idle) return false;
        mode_=FlightMode::Armed; return true;
    case Takeoff:
        if(!sensorFault_ && (mode_==FlightMode::Takeoff || mode_==FlightMode::Cruise)
           && std::isfinite(c.altitude) && std::abs(c.altitude-target_)<0.01) return true;
        if(sensorFault_ || mode_!=FlightMode::Armed || !std::isfinite(c.altitude) || c.altitude<10 || c.altitude>500) return false;
        target_=c.altitude; mode_=FlightMode::Takeoff; return true;
    case Return:
        if(mode_!=FlightMode::Cruise) return false;
        target_=0; mode_=FlightMode::Return; return true;
    case Land:
        // Посадка на земле безопасна: подтверждаем уже достигнутое состояние.
        target_=0; mode_=FlightMode::Land; return true;
    case Stop: target_=altitude_; mode_=FlightMode::Fault; return true;
    default:return false;
    }
}
void UavSimulator::read() {
    while(socket_.hasPendingDatagrams()) {
        const auto datagram=socket_.receiveDatagram();
        if(!running() || datagram.senderPort()!=stationPort_ || !datagram.senderAddress().isLoopback()) continue;
        Frame frame; CommandData data;
        if(!decode(datagram.data(),frame).isEmpty() || frame.header.sysid!=StationId || frame.header.msgid!=CommandMessage || !unpack(frame.payload,data)) continue;
        emit commandReceived(data.command,data.operation);
        if(data.operation!=lastAck_.operation) {
            // Старый номер операции никогда не исполняем повторно.
            if(lastAck_.operation && qint32(data.operation-lastAck_.operation)<=0) continue;
            lastAck_={data.operation,data.command,execute(data)};
        } else if(data.command!=lastAck_.command) continue;
        if(ackPolicy_==AckPolicy::Never || (ackPolicy_==AckPolicy::Random50 && QRandomGenerator::global()->bounded(2)==0)) {
            emit event(QStringLiteral("ACK пропущен; команда могла быть выполнена")); continue;
        }
        sendFrame(AckMessage,pack(lastAck_));
        if(data.command==GetParameters) sendFrame(ParametersMessage,"climb=10;max_alt=500");
        emit event(QStringLiteral("ACK операции %1: %2").arg(data.operation).arg(lastAck_.accepted?"принято":"отклонено"));
    }
}
