#pragma once
#include "safety.h"
#include <QUdpSocket>
#include <QQueue>

class TelemetryModel final : public QObject {
    Q_OBJECT
public:
    explicit TelemetryModel(QObject *parent=nullptr):QObject(parent){}
    double latitude() const { return data_.latitude; }
    double longitude() const { return data_.longitude; }
    double altitude() const { return data_.altitude; }
    bool fault() const { return data_.sensorFault; }
    bool hasData() const { return hasData_; }
    QDateTime lastPacket() const { return QDateTime::fromMSecsSinceEpoch(data_.timestamp); }
    const MyProtocol::Telemetry &data() const { return data_; }
    void update(const MyProtocol::Telemetry &data) { data_=data; hasData_=true; emit positionChanged(); }
signals:
    void positionChanged();
private:
    MyProtocol::Telemetry data_;
    bool hasData_=false;
};

// Общий сетевой слой: транспорт и соединение небольших классов безопасности.
class MyProtocolManager final : public QObject {
    Q_OBJECT
public:
    explicit MyProtocolManager(TelemetryModel &model,QObject *parent=nullptr);
    bool start(quint16 port=14540,bool allowEphemeralPort=false);
    void stop();
    bool isOpen() const { return socket_.state()==QAbstractSocket::BoundState; }
    quint16 localPort() const { return socket_.localPort(); }
    bool waiting() const { return tracker_.waiting(); }
    FlightMode mode() const { return flight_.mode(); }
    LinkState linkState() const { return link_.state(); }
    bool telemetryFresh() const {
        const auto age=QDateTime::currentMSecsSinceEpoch()-model_.data().timestamp;
        return model_.hasData() && age>=0 && age<=2000;
    }
    bool canCommand(quint16 command) const { return commandProblem(command).isEmpty(); }
    QString commandProblem(quint16 command) const;
    quint64 received() const { return received_; }
    quint64 errors() const { return errors_; }
    quint64 rejected() const { return rejected_; }
    quint64 quarantinedPackets() const { return quarantinedPackets_; }
    quint64 lost() const { return lost_; }
    double rejectionPercent() const { return received_?100.0*(errors_+rejected_+quarantinedPackets_)/received_:0; }
    bool quarantined() const { return quarantineUntil_>clock_.elapsed(); }
    int packetsPerSecond() const { return int(packetTimes_.size()); }
    qint64 packetAgeMs() const { return link_.ageMs(); }
    QString peerText() const;
    void sendCommand(quint16 command,double altitude=0);
public slots:
    void sendTakeoff(double altitude) { sendCommand(MyProtocol::Takeoff,altitude); }
    void sendLand() { sendCommand(MyProtocol::Land); }
signals:
    void portChanged(bool open);
    void countersChanged();
    void stateChanged();
    void event(const QString &category,const QString &message);
    void commandChanged(const QString &message,const QString &tone);
private:
    void read();
    void poll();
    void log(const QString &category,const QString &reason,bool known=true);
    void sendFrame(quint8 type,const QByteArray &payload);
    void badData(const QString &reason);
    bool acceptSequence(quint16 seq);
    static FlightMode targetMode(quint16 command);
    TelemetryModel &model_;
    QUdpSocket socket_;
    FlightStateMachine flight_;
    TelemetryValidator validator_;
    LinkMonitor link_;
    CommandTracker tracker_;
    QTimer pollTimer_;
    QElapsedTimer clock_;
    QQueue<qint64> packetTimes_;
    QHostAddress peer_;
    quint16 peerPort_=0,seq_=0,lastSeq_=0;
    bool hasSequence_=false,takeoffAccepted_=false,quarantineActive_=false,wasFresh_=false;
    FlightMode previous_=FlightMode::Idle;
    quint64 received_=0,errors_=0,rejected_=0,quarantinedPackets_=0,lost_=0;
    int invalidRun_=0;
    qint64 quarantineUntil_=0;
};

class UavSimulator final : public QObject {
    Q_OBJECT
public:
    enum class AckPolicy { Random50, Always, Never };
    explicit UavSimulator(QObject *parent=nullptr);
    bool start(quint16 port=14540);
    void stop();
    void setDestinationPort(quint16 port) { stationPort_=port; }
    quint16 destinationPort() const { return stationPort_; }
    void setAckPolicy(AckPolicy policy) { ackPolicy_=policy; }
    void setSilentAck(bool silent) { ackPolicy_=silent?AckPolicy::Never:AckPolicy::Random50; }
    void setFault(bool fault) { sensorFault_=fault; }
    void setHoldTakeoff(bool hold) { holdTakeoff_=hold; }
    void corruptNext() { corrupt_=true; }
    void badCoordinates(int count=1) { badCoordinates_=count; }
    void jumpAltitude() { jump_=true; }
    void skipTwo() { seq_+=2; }
    double altitude() const { return altitude_; }
    bool running() const { return timer_.isActive(); }
    quint16 localPort() const { return socket_.localPort(); }
signals:
    void stateChanged();
    void telemetrySent(double altitude,quint64 count);
    void commandReceived(quint16 command,quint32 operation);
    void event(const QString &message);
private:
    void tick();
    void read();
    void sendFrame(quint8 type,const QByteArray &payload,bool corrupt=false);
    bool execute(const MyProtocol::CommandData &data);
    QUdpSocket socket_;
    QTimer timer_;
    QElapsedTimer motionClock_;
    quint16 stationPort_=14540,seq_=0;
    quint64 sent_=0;
    bool sensorFault_=false,holdTakeoff_=false,corrupt_=false,jump_=false;
    int badCoordinates_=0;
    double altitude_=0,target_=0;
    FlightMode mode_=FlightMode::Idle;
    AckPolicy ackPolicy_=AckPolicy::Random50;
    MyProtocol::Ack lastAck_;
};
