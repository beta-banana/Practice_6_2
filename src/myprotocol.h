#pragma once
#include <QByteArray>
#include <QDataStream>
#include <QDateTime>
#include <QString>

// Учебный протокол: один кадр в одной UDP-датаграмме, little-endian.
namespace MyProtocol {
constexpr quint8 Magic = 0xA6, Version = 1, StationId = 255, AircraftId = 1;
constexpr int HeaderSize = 9;
enum Message : quint8 { TelemetryMessage = 1, CommandMessage = 2, AckMessage = 3, ParametersMessage = 4 };
enum Command : quint16 { Arm = 1, Takeoff = 2, Return = 3, Land = 4, Stop = 5, GetParameters = 6 };
struct ProtocolHeader {
    quint8 magic = Magic, version = Version, len = 0;
    quint16 seq = 0;
    quint8 sysid = 0, msgid = 0;
    quint16 checksum = 0;
};
struct Frame { ProtocolHeader header; QByteArray payload; };
struct Telemetry {
    qint64 timestamp = 0;
    double latitude = 55.75222, longitude = 37.61556, altitude = 0;
    quint8 mode = 0;
    bool sensorFault = false;
};
struct CommandData { quint32 operation = 0; quint16 command = 0; double altitude = 0; };
struct Ack { quint32 operation = 0; quint16 command = 0; bool accepted = false; };
void configure(QDataStream &stream);
quint16 crc16(const QByteArray &bytes);
QByteArray encode(quint16 seq, quint8 sysid, quint8 msgid, const QByteArray &payload);
QString decode(const QByteArray &bytes, Frame &frame);
QByteArray pack(const Telemetry &data);
QByteArray pack(const CommandData &data);
QByteArray pack(const Ack &data);
bool unpack(const QByteArray &bytes, Telemetry &data);
bool unpack(const QByteArray &bytes, CommandData &data);
bool unpack(const QByteArray &bytes, Ack &data);
}
