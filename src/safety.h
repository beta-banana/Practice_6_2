#pragma once
#include "myprotocol.h"
#include <QObject>
#include <QElapsedTimer>
#include <QTimer>

enum class FlightMode { Idle, Armed, Takeoff, Cruise, Return, Land, Fault };
enum class LinkState { Normal, Degraded, Lost, Recovering };
QString modeName(FlightMode mode);
QString linkName(LinkState state);

// Только разрешённые переходы; UI не может записать режим напрямую.
class FlightStateMachine final : public QObject {
    Q_OBJECT
public:
    explicit FlightStateMachine(QObject *parent=nullptr);
    FlightMode mode() const { return current_; }
    bool canTransition(FlightMode next) const;
    bool requestTransition(FlightMode next);
    void detectFault(const QString &reason);
    void commandFailed(FlightMode previous);
signals:
    void modeChanged(FlightMode mode);
    void transitionRejected(FlightMode from, FlightMode to, const QString &reason);
    void faultDetected(const QString &reason);
private:
    void enter(FlightMode next);
    FlightMode current_=FlightMode::Idle;
    QTimer takeoffTimer_;
};
class TelemetryValidator {
public:
    QString validate(const MyProtocol::Telemetry &data, qint64 now);
    void reset() { hasLast_=false; }
private:
    bool hasLast_=false;
    MyProtocol::Telemetry last_;
};
class LinkMonitor final : public QObject {
    Q_OBJECT
public:
    explicit LinkMonitor(QObject *parent=nullptr);
    LinkState state() const { return state_; }
    qint64 ageMs() const { return silence_.isValid()?silence_.elapsed():-1; }
    void onPacketReceived();
    void reset();
    void check();
signals:
    void linkStateChanged(LinkState state);
private:
    void setState(LinkState next);
    LinkState state_=LinkState::Lost;
    QElapsedTimer silence_;
    QTimer timer_;
};
class CommandTracker final : public QObject {
    Q_OBJECT
public:
    explicit CommandTracker(QObject *parent=nullptr);
    bool waiting() const { return waiting_; }
    MyProtocol::CommandData pending() const { return pending_; }
    bool sendCommand(quint16 command,double altitude=0);
    bool onAckReceived(const MyProtocol::Ack &ack);
    void cancel(const QString &reason);
    static bool isCritical(int command) { return command!=MyProtocol::GetParameters; }
signals:
    void transmit(const MyProtocol::CommandData &data,int attempt);
    void completed(bool accepted,const QString &reason);
private:
    void attempt();
    void finish(bool accepted,const QString &reason);
    bool waiting_=false;
    int attempts_=0;
    quint32 nextOperation_=0;
    MyProtocol::CommandData pending_;
    QTimer timer_;
};
Q_DECLARE_METATYPE(FlightMode)
Q_DECLARE_METATYPE(LinkState)
Q_DECLARE_METATYPE(MyProtocol::CommandData)
