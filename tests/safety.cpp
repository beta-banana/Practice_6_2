#include "safety.h"
#include <QtTest>
#include <limits>
using namespace MyProtocol;
class SafetyTests : public QObject {
 Q_OBJECT
private slots:
 void forbiddenTransitions() {
  FlightStateMachine f; QSignalSpy rejected(&f,&FlightStateMachine::transitionRejected);
  QVERIFY(!f.requestTransition(FlightMode::Takeoff)); QCOMPARE(rejected.size(),1);
  QVERIFY(f.requestTransition(FlightMode::Armed)); QVERIFY(f.requestTransition(FlightMode::Takeoff));
  QVERIFY(!f.requestTransition(FlightMode::Armed));
  f.commandFailed(FlightMode::Armed); QCOMPARE(f.mode(),FlightMode::Armed);
  f.detectFault("sensor"); QCOMPARE(f.mode(),FlightMode::Fault);
  QVERIFY(!f.requestTransition(FlightMode::Takeoff)); QVERIFY(f.requestTransition(FlightMode::Land));
  QVERIFY(f.requestTransition(FlightMode::Idle));
 }
 void emergencyStopDuringReturnAndLanding() {
  FlightStateMachine f;
  QVERIFY(f.requestTransition(FlightMode::Armed)); QVERIFY(f.requestTransition(FlightMode::Takeoff));
  QVERIFY(f.requestTransition(FlightMode::Cruise)); QVERIFY(f.requestTransition(FlightMode::Return));
  QVERIFY(f.requestTransition(FlightMode::Fault)); QVERIFY(f.requestTransition(FlightMode::Land));
  QVERIFY(f.requestTransition(FlightMode::Fault));
 }
 void validationKeepsLastGoodValue() {
  TelemetryValidator v; Telemetry t; t.timestamp=100000;
  QVERIFY(v.validate(t,100000).isEmpty());
  t.timestamp+=100; t.latitude=999; QVERIFY(!v.validate(t,t.timestamp).isEmpty());
  t.latitude=55; t.altitude=800; QVERIFY(!v.validate(t,t.timestamp).isEmpty());
  t.altitude=1; QVERIFY(v.validate(t,t.timestamp).isEmpty());
  t.timestamp+=100; t.altitude=std::numeric_limits<double>::quiet_NaN(); QVERIFY(!v.validate(t,t.timestamp).isEmpty());
  t.altitude=1; QVERIFY(!v.validate(t,t.timestamp+2001).isEmpty());
  QVERIFY(!v.validate(t,t.timestamp-1).isEmpty());
 }
 void linkHierarchy() {
  LinkMonitor l; QSignalSpy events(&l,&LinkMonitor::linkStateChanged);
  QCOMPARE(l.state(),LinkState::Lost); l.onPacketReceived(); QCOMPARE(l.state(),LinkState::Recovering);
  l.onPacketReceived(); QCOMPARE(l.state(),LinkState::Normal);
  QTRY_COMPARE_WITH_TIMEOUT(l.state(),LinkState::Degraded,1500);
  QTRY_COMPARE_WITH_TIMEOUT(l.state(),LinkState::Lost,2500);
  l.onPacketReceived(); QCOMPARE(l.state(),LinkState::Recovering);
  l.onPacketReceived(); QCOMPARE(l.state(),LinkState::Normal);
  QVERIFY(events.size()>=6);
 }
 void exactlyThreeAttempts() {
  CommandTracker c; QSignalSpy sends(&c,&CommandTracker::transmit); QSignalSpy done(&c,&CommandTracker::completed);
  QVERIFY(c.sendCommand(Takeoff,80)); QVERIFY(!c.sendCommand(Land));
  QTRY_COMPARE_WITH_TIMEOUT(done.size(),1,3600); QCOMPARE(sends.size(),3); QVERIFY(!c.waiting());
  QVERIFY(!done[0][0].toBool());
  for(const auto &s:sends) QCOMPARE(qvariant_cast<CommandData>(s[0]).operation,quint32(1));
 }
 void ackCancelsRetriesAndLateAckIgnored() {
  CommandTracker c; QSignalSpy sends(&c,&CommandTracker::transmit);
  QVERIFY(c.sendCommand(Takeoff,80));
  QVERIFY(!c.onAckReceived(Ack{1,Land,true}));
  QVERIFY(c.onAckReceived(Ack{1,Takeoff,true}));
  QTest::qWait(1100); QCOMPARE(sends.size(),1);
  QVERIFY(c.sendCommand(Takeoff,90)); QVERIFY(!c.onAckReceived(Ack{1,Takeoff,true})); QVERIFY(c.waiting());
  QVERIFY(c.onAckReceived(Ack{2,Takeoff,true}));
  QVERIFY(CommandTracker::isCritical(Takeoff)); QVERIFY(!CommandTracker::isCritical(GetParameters));
 }
 void takeoffTimerAndCancellation() {
  FlightStateMachine timeout,finished;
  QVERIFY(timeout.requestTransition(FlightMode::Armed)); QVERIFY(timeout.requestTransition(FlightMode::Takeoff));
  QVERIFY(finished.requestTransition(FlightMode::Armed)); QVERIFY(finished.requestTransition(FlightMode::Takeoff));
  QVERIFY(finished.requestTransition(FlightMode::Cruise));
  QSignalSpy fault(&timeout,&FlightStateMachine::faultDetected);
  QTRY_COMPARE_WITH_TIMEOUT(timeout.mode(),FlightMode::Fault,31500);
  QCOMPARE(finished.mode(),FlightMode::Cruise); QCOMPARE(fault.size(),1);
 }
};
QTEST_GUILESS_MAIN(SafetyTests)
#include "safety.moc"
