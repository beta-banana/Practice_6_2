#include "mainwindow.h"
#include <QtTest>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDir>
class DashboardTests : public QObject {
 Q_OBJECT
private slots:
 void initTestCase() { installTheme(); }
 void operatorScenario() {
  MainWindow w(0); w.show(); w.startDemo(); QTest::qWait(150);
  auto takeoff=w.findChild<QPushButton*>("btnTakeoff"); QVERIFY(takeoff); QVERIFY(!takeoff->isEnabled());
  auto arm=w.findChild<QPushButton*>("btnArm"); QVERIFY(arm);
  auto mode=w.findChild<QLabel*>("labelFlightMode"); QVERIFY(mode); QVERIFY(mode->text().contains("Idle"));
  auto link=w.findChild<QLabel*>("labelLinkStatus"); QVERIFY(link); QVERIFY(link->text().contains("Lost"));
  const QString dir=QDir(QCoreApplication::applicationDirPath()).filePath("verification"); QDir().mkpath(dir);
  QVERIFY(w.grab().save(dir+"/00-start.png"));
  for(auto *button:w.findChildren<QPushButton*>())
   if(button->text().contains("канал")) QVERIFY2(button->height()>=32,"Кнопка канала сжата и обрезает текст");
  auto controls=w.findChild<QPushButton*>("simulatorControls"); QVERIFY(controls); controls->click();
  auto transmission=w.findChild<QPushButton*>("simulatorTransmission1"); QVERIFY(transmission);
  auto ack=w.findChild<QComboBox*>("ackPolicy"); QVERIFY(ack); ack->setCurrentIndex(1);
  transmission->click(); QTRY_VERIFY(link->text().contains("Normal"));
  QVERIFY(w.findChild<QWidget*>("simulator")->grab().save(dir+"/06-simulator.png"));
  arm->click(); QTRY_VERIFY(mode->text().contains("Armed"));
  auto target=w.findChild<QDoubleSpinBox*>("spinTakeoffAltitude"); target->setValue(10);
  QTRY_VERIFY(takeoff->isEnabled()); takeoff->click(); QTRY_VERIFY_WITH_TIMEOUT(mode->text().contains("Cruise"),3500);
  QVERIFY(w.grab().save(dir+"/07-flight.png"));
  auto fault=w.findChild<QPushButton*>("simSensorFault"); QVERIFY(fault); fault->click();
  QTRY_VERIFY(mode->text().contains("Fault")); QVERIFY(!takeoff->isEnabled());
  auto land=w.findChild<QPushButton*>("btnLand"); QVERIFY(land); QVERIFY(land->isEnabled());
  QVERIFY(w.grab().save(dir+"/02-fault.png"));
  fault->click(); land->click(); QTRY_VERIFY_WITH_TIMEOUT(mode->text().contains("Idle"),3500);
  QVERIFY(w.grab().save(dir+"/01-connected.png"));
  transmission->click(); QTRY_VERIFY_WITH_TIMEOUT(link->text().contains("Degraded"),1500);
  auto params=w.findChild<QPushButton*>("btnParameters"); QVERIFY(params); QVERIFY(params->isEnabled()); QVERIFY(!arm->isEnabled());
  QVERIFY(w.grab().save(dir+"/03-degraded.png"));
  QTRY_VERIFY_WITH_TIMEOUT(link->text().contains("Lost"),2500); QVERIFY(!params->isEnabled());
  QVERIFY(w.grab().save(dir+"/04-lost.png"));
  transmission->click(); QTRY_VERIFY(link->text().contains("Normal")); QVERIFY(arm->isEnabled());
  auto corrupt=w.findChild<QPushButton*>("simCorrupt"); QVERIFY(corrupt); corrupt->click();
  auto errors=w.findChild<QLabel*>("labelErrors"); QVERIFY(errors); QTRY_COMPARE(errors->text(),QString("1"));
  auto bad=w.findChild<QPushButton*>("simBadThree"); QVERIFY(bad); bad->click();
  auto quality=w.findChild<QLabel*>("labelDataTrust"); QVERIFY(quality); QTRY_VERIFY(quality->text().contains("недоверенные"));
  QVERIFY(w.grab().save(dir+"/05-quarantine.png"));
 }
};
QTEST_MAIN(DashboardTests)
#include "dashboard.moc"
