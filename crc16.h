#ifndef CRC16_H
#define CRC16_H

#include <QtGlobal>
#include <QByteArray>

namespace Crc16 {

quint16 calculate(const QByteArray &frame);

bool verify(const QByteArray &frame);

} // namespace Crc16

#endif // CRC16_H