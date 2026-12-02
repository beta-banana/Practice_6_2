#include "safety.h"
#include <cmath>
QString modeName(FlightMode m) {
    switch(m) {
    case FlightMode::Idle:return "Idle — ожидание";
    case FlightMode::Armed:return "Armed — готов";
    case FlightMode::Takeoff:return "Takeoff — взлёт";
    case FlightMode::Cruise:return "Cruise — полёт";
    case FlightMode::Return:return "Return — возврат";
    case FlightMode::Land:return "Land — посадка";
    case FlightMode::Fault:return "Fault — авария";
    }
    return {};
}
QString linkName(LinkState s) {
    switch(s) {
    case LinkState::Normal:return "Normal — связь установлена";
    case LinkState::Degraded:return "Degraded — канал деградирует";
    case LinkState::Lost:return "Lost — связь потеряна";
    case LinkState::Recovering:return "Recovering — проверка данных";
    }
    return {};
}
FlightStateMachine::FlightStateMachine(QObject *p):QObject(p) {
    takeoffTimer_.setSingleShot(true);
    takeoffTimer_.setTimerType(Qt::PreciseTimer);
    takeoffTimer_.setInterval(30000);
    connect(&takeoffTimer_,&QTimer::timeout,this,[this]{
        if(current_==FlightMode::Takeoff) detectFault(QStringLiteral("взлёт не завершён"));
    });
}
bool FlightStateMachine::canTransition(FlightMode next) const {
    // Таблица из методички; Fault также доступен для аварийного Stop в Return/Land.
    switch(current_) {
    case FlightMode::Idle: return next==FlightMode::Armed;
    case FlightMode::Armed: return next==FlightMode::Takeoff || next==FlightMode::Fault;
    case FlightMode::Takeoff: return next==FlightMode::Cruise || next==FlightMode::Fault;
    case FlightMode::Cruise: return next==FlightMode::Return || next==FlightMode::Land || next==FlightMode::Fault;
    case FlightMode::Return: return next==FlightMode::Land || next==FlightMode::Fault;
    case FlightMode::Land: return next==FlightMode::Idle || next==FlightMode::Fault;
    case FlightMode::Fault: return next==FlightMode::Land;
    }
    return false;
}
bool FlightStateMachine::requestTransition(FlightMode next) {
    if(!canTransition(next)) {
        emit transitionRejected(current_,next,QStringLiteral("Переход %1 → %2 запрещён").arg(modeName(current_),modeName(next)));
        return false;
    }
    enter(next); return true;
}
void FlightStateMachine::enter(FlightMode next) {
    takeoffTimer_.stop(); current_=next;
    if(next==FlightMode::Takeoff) takeoffTimer_.start();
    emit modeChanged(next);
}
void FlightStateMachine::detectFault(const QString &reason) {
    if(current_==FlightMode::Fault) return;
    enter(FlightMode::Fault); emit faultDetected(reason);
}
void FlightStateMachine::commandFailed(FlightMode previous) {
    // Служебный откат, не операторский переход. Настоящую аварию не отменяем.
    if(current_!=FlightMode::Fault) enter(previous);
}
QString TelemetryValidator::validate(const MyProtocol::Telemetry &t,qint64 now) {
    if(!std::isfinite(t.latitude)||!std::isfinite(t.longitude)||!std::isfinite(t.altitude))
        return QStringLiteral("Телеметрия содержит NaN/Inf");
    if(std::abs(t.latitude)>90 || std::abs(t.longitude)>180 || t.altitude<0 || t.altitude>5000)
        return QStringLiteral("Телеметрия вне диапазона");
    if(t.timestamp>now || now-t.timestamp>2000) return QStringLiteral("Данные устарели или время из будущего");
    if(hasLast_) {
        const qint64 dt=t.timestamp-last_.timestamp;
        if(dt<=0) return QStringLiteral("Повторная или старая временная метка");
        if(std::abs(t.altitude-last_.altitude)>15.0*(dt/1000.0)+0.01)
            return QStringLiteral("Физически невозможный скачок высоты");
    }
    last_=t; hasLast_=true; return {};
}
LinkMonitor::LinkMonitor(QObject *p):QObject(p) {
    timer_.setInterval(50);
    connect(&timer_,&QTimer::timeout,this,&LinkMonitor::check);
    timer_.start();
}
void LinkMonitor::setState(LinkState next) {
    if(state_==next) return;
    state_=next; emit linkStateChanged(next);
}
void LinkMonitor::onPacketReceived() {
    silence_.restart();
    if(state_==LinkState::Lost || state_==LinkState::Degraded) setState(LinkState::Recovering);
    else if(state_==LinkState::Recovering) setState(LinkState::Normal);
}
void LinkMonitor::reset() { silence_.invalidate(); setState(LinkState::Lost); }
void LinkMonitor::check() {
    if(!silence_.isValid()) return;
    if(silence_.elapsed()>=3000) setState(LinkState::Lost);
    else if(silence_.elapsed()>=1000) setState(LinkState::Degraded);
}
CommandTracker::CommandTracker(QObject *p):QObject(p) {
    timer_.setSingleShot(true); timer_.setInterval(1000); timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_,&QTimer::timeout,this,[this]{
        if(attempts_<3) attempt();
        else finish(false,QStringLiteral("Подтверждение не получено; результат команды неизвестен"));
    });
}
bool CommandTracker::sendCommand(quint16 command,double altitude) {
    if(waiting_) return false;
    if(++nextOperation_==0) ++nextOperation_;
    pending_={nextOperation_,command,altitude}; waiting_=true; attempts_=0; attempt(); return true;
}
void CommandTracker::attempt() {
    ++attempts_; timer_.start(); emit transmit(pending_,attempts_);
}
bool CommandTracker::onAckReceived(const MyProtocol::Ack &a) {
    if(!waiting_||a.operation!=pending_.operation||a.command!=pending_.command) return false;
    finish(a.accepted,a.accepted?QStringLiteral("Команда принята"):QStringLiteral("Команда отклонена бортом")); return true;
}
void CommandTracker::finish(bool accepted,const QString &reason) {
    timer_.stop(); waiting_=false; emit completed(accepted,reason);
}
void CommandTracker::cancel(const QString &reason) { if(waiting_) finish(false,reason); }
