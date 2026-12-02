#include "myprotocol.h"
#include <QIODevice>
namespace MyProtocol {
void configure(QDataStream &s) {
    s.setByteOrder(QDataStream::LittleEndian);
    s.setVersion(QDataStream::Qt_6_5);
    s.setFloatingPointPrecision(QDataStream::DoublePrecision);
}
quint16 crc16(const QByteArray &bytes) {
    quint16 crc=0xFFFF;
    for (unsigned char byte: bytes) {
        crc ^= quint16(byte)<<8;
        for (int bit=0;bit<8;++bit)
            crc = crc & 0x8000 ? quint16((crc<<1)^0x1021) : quint16(crc<<1);
    }
    return crc;
}
QByteArray encode(quint16 seq, quint8 sysid, quint8 msgid, const QByteArray &payload) {
    if (payload.size()>255) return {};
    QByteArray prefix;
    QDataStream out(&prefix,QIODevice::WriteOnly); configure(out);
    out<<Magic<<Version<<quint8(payload.size())<<seq<<sysid<<msgid;
    const auto crc=crc16(prefix+payload);
    out<<crc;
    prefix+=payload;
    return prefix;
}
QString decode(const QByteArray &bytes, Frame &frame) {
    if (bytes.size()<HeaderSize) return QStringLiteral("Неполный заголовок");
    Frame parsed;
    QDataStream in(bytes); configure(in);
    auto &h=parsed.header;
    in>>h.magic>>h.version>>h.len>>h.seq>>h.sysid>>h.msgid>>h.checksum;
    if(h.magic!=Magic) return QStringLiteral("Неверный маркер");
    if(h.version!=Version) return QStringLiteral("Неподдерживаемая версия");
    if(bytes.size()!=HeaderSize+h.len) return QStringLiteral("Неверная длина кадра");
    parsed.payload=bytes.mid(HeaderSize);
    if(crc16(bytes.left(7)+parsed.payload)!=h.checksum) return QStringLiteral("Ошибка CRC");
    frame=parsed;
    return {};
}
QByteArray pack(const Telemetry &t) {
    QByteArray b; QDataStream s(&b,QIODevice::WriteOnly); configure(s);
    s<<t.timestamp<<t.latitude<<t.longitude<<t.altitude<<t.mode<<quint8(t.sensorFault); return b;
}
QByteArray pack(const CommandData &c) {
    QByteArray b; QDataStream s(&b,QIODevice::WriteOnly); configure(s);
    s<<c.operation<<c.command<<c.altitude; return b;
}
QByteArray pack(const Ack &a) {
    QByteArray b; QDataStream s(&b,QIODevice::WriteOnly); configure(s);
    s<<a.operation<<a.command<<quint8(a.accepted); return b;
}
bool unpack(const QByteArray &b, Telemetry &t) {
    if(b.size()!=34) return false;
    QDataStream s(b); configure(s); quint8 fault;
    s>>t.timestamp>>t.latitude>>t.longitude>>t.altitude>>t.mode>>fault;
    t.sensorFault=fault!=0;
    return s.status()==QDataStream::Ok && fault<=1 && t.mode<=6;
}
bool unpack(const QByteArray &b, CommandData &c) {
    if(b.size()!=14) return false;
    QDataStream s(b); configure(s); s>>c.operation>>c.command>>c.altitude;
    return s.status()==QDataStream::Ok;
}
bool unpack(const QByteArray &b, Ack &a) {
    if(b.size()!=7) return false;
    QDataStream s(b); configure(s); quint8 accepted;
    s>>a.operation>>a.command>>accepted; a.accepted=accepted!=0;
    return s.status()==QDataStream::Ok && accepted<=1;
}
}
