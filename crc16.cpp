#include "crc16.h"

quint16 Crc16::calculate(const QByteArray &frame)
{
    quint16 crc = 0xFFFF;
    for (int i = 0; i < frame.size(); i++) {
        crc ^= static_cast<quint8>(frame.at(i));
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc = crc >> 1;
            }
        }
    }
    return crc;
}

bool Crc16::verify(const QByteArray &frame)
{
    if (frame.size() < 3)
        return false;

    QByteArray dataSection = frame.left(frame.size() - 2);
    quint16 calculated = calculate(dataSection);

    quint16 received = (static_cast<quint8>(frame.at(frame.size() - 1)) << 8)
                     |  static_cast<quint8>(frame.at(frame.size() - 2));

    return calculated == received;
}