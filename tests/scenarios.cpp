#include "network.h"
#include <QtTest>
using namespace MyProtocol;
class Scenarios : public QObject {
 Q_OBJECT
private slots:
 void initialAndForbidden() {
  TelemetryModel m; MyProtocolManager s(m); QVERIFY(s.start(0));
  QCOMPARE(s.mode(),FlightMode::Idle); QCOMPARE(s.linkState(),LinkState::Lost);
  QVERIFY(!s.canCommand(Takeoff)); QSignalSpy result(&s,&MyProtocolManager::commandChanged);
  s.sendTakeoff(50); QVERIFY(!result.isEmpty()); QCOMPARE(s.mode(),FlightMode::Idle);
 }
 void validationCrcAndQuarantine() {
  TelemetryModel m; MyProtocolManager s(m); UavSimulator u;
  QVERIFY(s.start(0)); QVERIFY(u.start(s.localPort()));
  QTRY_COMPARE(s.linkState(),LinkState::Normal);
  const auto original=m.altitude(); const auto errors=s.errors();
  u.corruptNext(); QTRY_COMPARE(s.errors(),errors+1); QCOMPARE(m.altitude(),original);
  const auto rejected=s.rejected();
  u.badCoordinates(); QTRY_COMPARE(s.rejected(),rejected+1); QCOMPARE(m.altitude(),original);
  QTest::qWait(150); u.jumpAltitude(); QTRY_COMPARE(s.rejected(),rejected+2);
  QTest::qWait(150); u.badCoordinates(3); QTRY_VERIFY(s.quarantined());
  const auto n=s.rejected(); const auto count=s.quarantinedPackets();
  QTRY_VERIFY(s.quarantinedPackets()>count); QCOMPARE(s.rejected(),n);
  QTRY_VERIFY_WITH_TIMEOUT(!s.quarantined(),10500);
  QTRY_COMPARE(s.linkState(),LinkState::Normal);
  QVERIFY(s.rejectionPercent()>0); QVERIFY(s.rejectionPercent()<=100);
 }
 void commandsAndFaultLanding() {
  TelemetryModel m; MyProtocolManager s(m); UavSimulator u;
  QVERIFY(s.start(0)); u.setAckPolicy(UavSimulator::AckPolicy::Always); QVERIFY(u.start(s.localPort()));
  QTRY_COMPARE(s.linkState(),LinkState::Normal);
  s.sendTakeoff(10); QCOMPARE(s.mode(),FlightMode::Idle);
  s.sendCommand(Arm); QTRY_VERIFY(!s.waiting()); QCOMPARE(s.mode(),FlightMode::Armed);
  s.sendTakeoff(10); QTRY_VERIFY(!s.waiting()); QCOMPARE(s.mode(),FlightMode::Takeoff);
  QTRY_COMPARE_WITH_TIMEOUT(s.mode(),FlightMode::Cruise,3000);
  u.setFault(true); QTRY_COMPARE(s.mode(),FlightMode::Fault);
  QVERIFY(!s.canCommand(Takeoff)); QVERIFY(s.canCommand(Land));
  s.sendLand(); QTRY_COMPARE_WITH_TIMEOUT(s.mode(),FlightMode::Idle,3000);
 }
 void threeAttemptsAndRollback() {
  TelemetryModel m; MyProtocolManager s(m); UavSimulator u;
  QVERIFY(s.start(0)); u.setAckPolicy(UavSimulator::AckPolicy::Always); QVERIFY(u.start(s.localPort()));
  QTRY_COMPARE(s.linkState(),LinkState::Normal); s.sendCommand(Arm); QTRY_VERIFY(!s.waiting());
  u.setAckPolicy(UavSimulator::AckPolicy::Never); QSignalSpy commands(&u,&UavSimulator::commandReceived);
  QSignalSpy result(&s,&MyProtocolManager::commandChanged);
  s.sendTakeoff(50); QTRY_VERIFY_WITH_TIMEOUT(!s.waiting(),3500);
  QCOMPARE(commands.size(),3); QCOMPARE(s.mode(),FlightMode::Armed);
  QVERIFY(result.last()[0].toString().contains("Подтверждение не получено"));
  QTest::qWait(500); QCOMPARE(s.mode(),FlightMode::Armed);
 }
 void degradedPolicyAndRecovery() {
  TelemetryModel m; MyProtocolManager s(m); UavSimulator u;
  QVERIFY(s.start(0)); QVERIFY(u.start(s.localPort())); QTRY_COMPARE(s.linkState(),LinkState::Normal);
  u.stop(); QTRY_COMPARE_WITH_TIMEOUT(s.linkState(),LinkState::Degraded,1500);
  QVERIFY(!s.canCommand(Takeoff)); QVERIFY(!s.canCommand(Arm)); QVERIFY(!s.canCommand(Land)); QVERIFY(s.canCommand(GetParameters));
  QTRY_COMPARE_WITH_TIMEOUT(s.linkState(),LinkState::Lost,2500); QVERIFY(!s.canCommand(GetParameters));
  QSignalSpy states(&s,&MyProtocolManager::stateChanged); QVERIFY(u.start(s.localPort()));
  QTRY_COMPARE(s.linkState(),LinkState::Recovering); QTRY_COMPARE(s.linkState(),LinkState::Normal); QVERIFY(states.size()>=2);
 }
 void retryArmAfterLostAckAndFaultOnGround() {
  TelemetryModel m; MyProtocolManager s(m); UavSimulator u;
  QVERIFY(s.start(0)); u.setAckPolicy(UavSimulator::AckPolicy::Never); QVERIFY(u.start(s.localPort()));
  QTRY_COMPARE(s.linkState(),LinkState::Normal); s.sendCommand(Arm);
  QTRY_VERIFY_WITH_TIMEOUT(!s.waiting(),3500); QCOMPARE(s.mode(),FlightMode::Idle);
  u.setAckPolicy(UavSimulator::AckPolicy::Always); s.sendCommand(Arm);
  QTRY_VERIFY(!s.waiting()); QCOMPARE(s.mode(),FlightMode::Armed);
 }
 void landingWhenBoardAlreadyOnGround() {
  TelemetryModel m; MyProtocolManager s(m); UavSimulator u;
  QVERIFY(s.start(0)); u.setAckPolicy(UavSimulator::AckPolicy::Always); QVERIFY(u.start(s.localPort()));
  QTRY_COMPARE(s.linkState(),LinkState::Normal); u.setFault(true); QTRY_COMPARE(s.mode(),FlightMode::Fault);
  s.sendLand(); QTRY_VERIFY(!s.waiting()); QTRY_COMPARE(s.mode(),FlightMode::Idle);
  QVERIFY(!s.canCommand(Arm)); u.setFault(false); QTRY_VERIFY(s.canCommand(Arm));
 }
 void lostLandingAckCanBeRecovered() {
  TelemetryModel m; MyProtocolManager s(m); UavSimulator u;
  QVERIFY(s.start(0)); u.setAckPolicy(UavSimulator::AckPolicy::Always); QVERIFY(u.start(s.localPort()));
  QTRY_COMPARE(s.linkState(),LinkState::Normal); s.sendCommand(Arm); QTRY_VERIFY(!s.waiting());
  s.sendTakeoff(10); QTRY_COMPARE_WITH_TIMEOUT(s.mode(),FlightMode::Cruise,3000);
  u.setAckPolicy(UavSimulator::AckPolicy::Never); s.sendLand(); QTRY_VERIFY_WITH_TIMEOUT(!s.waiting(),3500);
  QCOMPARE(s.mode(),FlightMode::Cruise); u.setAckPolicy(UavSimulator::AckPolicy::Always);
  s.sendLand(); QTRY_VERIFY(!s.waiting()); QTRY_COMPARE(s.mode(),FlightMode::Idle);
 }
 void staleMeasurementCannotEnableCriticalCommand() {
  TelemetryModel m; MyProtocolManager s(m); QUdpSocket sender; QVERIFY(s.start(0));
  for(quint16 seq=1;seq<=2;++seq) {
   Telemetry t; t.timestamp=QDateTime::currentMSecsSinceEpoch()-1900;
   sender.writeDatagram(encode(seq,1,TelemetryMessage,pack(t)),QHostAddress::LocalHost,s.localPort()); QTest::qWait(30);
  }
  QCOMPARE(s.linkState(),LinkState::Normal); QTest::qWait(250);
  QVERIFY(!s.canCommand(Arm)); QVERIFY(s.canCommand(GetParameters));
 }
 void sequenceWrapDuplicatesAndLoss() {
  TelemetryModel m; MyProtocolManager s(m); QUdpSocket sender; QVERIFY(s.start(0));
  auto send=[&](quint16 seq) { Telemetry t; t.timestamp=QDateTime::currentMSecsSinceEpoch(); sender.writeDatagram(encode(seq,1,TelemetryMessage,pack(t)),QHostAddress::LocalHost,s.localPort()); QTest::qWait(20); };
  send(65534); send(65535); send(0); send(3); QCOMPARE(s.lost(),quint64(2));
  const auto timestamp=m.data().timestamp; send(3); send(2); QCOMPARE(s.lost(),quint64(2)); QCOMPARE(m.data().timestamp,timestamp);
 }
};
QTEST_GUILESS_MAIN(Scenarios)
#include "scenarios.moc"
