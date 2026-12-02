#include "myprotocol.h"
#include <QtTest>
using namespace MyProtocol;
class ProtocolTests : public QObject {
 Q_OBJECT
private slots:
 void knownCrc() { QCOMPARE(crc16("123456789"), quint16(0x29B1)); }
 void frameRoundtrip() {
  Telemetry t; t.timestamp=12345678; t.altitude=42.5;
  const auto bytes=encode(65535,1,TelemetryMessage,pack(t));
  QCOMPARE(bytes.size(),43); // 9-byte header + 34-byte telemetry
  QCOMPARE(quint8(bytes[0]),quint8(0xA6));
  QCOMPARE(quint8(bytes[3]),quint8(255));
  Frame f; QVERIFY(decode(bytes,f).isEmpty());
  QCOMPARE(f.header.seq,quint16(65535));
  Telemetry result; QVERIFY(unpack(f.payload,result));
  QCOMPARE(result.altitude,42.5); QCOMPARE(result.timestamp,qint64(12345678));
 }
 void damagedFrame() {
  auto bytes=encode(1,1,TelemetryMessage,pack(Telemetry{}));
  QVERIFY(bytes.size()>9); bytes[10]=char(bytes[10]^1);
  Frame f; QVERIFY(!decode(bytes,f).isEmpty());
 }
 void invalidLengthAndVersion() {
  Frame f; QVERIFY(!decode({},f).isEmpty());
  auto b=encode(3,1,AckMessage,pack(Ack{8,Takeoff,true}));
  QVERIFY(!decode(b.chopped(1),f).isEmpty());
  QVERIFY(!decode(b+"x",f).isEmpty());
  b[1]=2; QVERIFY(!decode(b,f).isEmpty());
 }
 void payloadBoundaries() {
  Ack a; QVERIFY(!unpack(QByteArray(6,0),a));
  QVERIFY(!unpack(QByteArray(8,0),a));
  QVERIFY(encode(1,1,1,QByteArray(256,0)).isEmpty());
  Frame f; QVERIFY(decode(encode(1,255,CommandMessage,pack(CommandData{123,Takeoff,80})),f).isEmpty());
  CommandData c; QVERIFY(unpack(f.payload,c)); QCOMPARE(c.operation,quint32(123)); QCOMPARE(c.altitude,80.0);
 }
};
QTEST_GUILESS_MAIN(ProtocolTests)
#include "protocol.moc"
