#include "modbusclient.h"
#include "crc16.h"
#include <QDebug>

ModbusClient::ModbusClient(QObject *parent)
    : QObject(parent)
    , m_serialPort(new QSerialPort(this))
    , m_responseTimer(new QTimer(this))
    , m_timedOut(false)
{
    m_responseTimer->setSingleShot(true);
    connect(m_responseTimer, &QTimer::timeout, this, [this]() {
        m_timedOut = true;
    });
}

ModbusClient::~ModbusClient()
{
    closePort();
}

bool ModbusClient::openPort(const QString &portName, qint32 baudRate,
                            QSerialPort::DataBits dataBits,
                            QSerialPort::StopBits stopBits,
                            QSerialPort::Parity parity)
{
    m_serialPort->setPortName(portName);
    m_serialPort->setBaudRate(baudRate);
    m_serialPort->setDataBits(dataBits);
    m_serialPort->setStopBits(stopBits);
    m_serialPort->setParity(parity);
    return m_serialPort->open(QIODevice::ReadWrite);
}

void ModbusClient::closePort()
{
    if (m_serialPort->isOpen())
        m_serialPort->close();
}

bool ModbusClient::isOpen() const
{
    return m_serialPort->isOpen();
}

QString ModbusClient::errorString() const
{
    return m_serialPort->errorString();
}

QSerialPort *ModbusClient::serialPort() const
{
    return m_serialPort;
}

quint16 ModbusClient::calculateCRC(const QByteArray &frame)
{
    return Crc16::calculate(frame);
}

bool ModbusClient::verifyCRC(const QByteArray &frame)
{
    return Crc16::verify(frame);
}

int ModbusClient::sendAndWait(const QByteArray &request, QByteArray *response, int timeoutMs)
{
    if (!m_serialPort->isOpen())
        return -1;

    m_serialPort->clear(QSerialPort::AllDirections);
    m_receiveBuffer.clear();
    m_timedOut = false;

    qint64 written = m_serialPort->write(request);
    if (written < 0 || written != request.size())
        return -2;

    if (!m_serialPort->waitForBytesWritten(timeoutMs / 2))
        return -3;

    m_responseTimer->start(timeoutMs / 2);

    while (true) {
        if (m_timedOut)
            return -4;

        if (m_serialPort->waitForReadyRead(50)) {
            QByteArray chunk = m_serialPort->readAll();
            m_receiveBuffer.append(chunk);

            // 检查是否收到完整帧：至少从站地址+功能码+若干数据+2字节CRC
            // Modbus RTU 响应最小长度 5 字节（地址+功能码+异常码/数据+CRC）
            if (m_receiveBuffer.size() >= 5) {
                // 对于正常响应: 地址+功能码+字节数+数据+CRC
                // 对于异常响应: 地址+功能码(高位置1)+异常码+CRC (共5字节)
                quint8 funcCode = static_cast<quint8>(m_receiveBuffer.at(1));
                if (funcCode & 0x80) {
                    // 异常响应，固定5字节
                    if (m_receiveBuffer.size() >= 5) {
                        break;
                    }
                } else {
                    // 正常响应
                    if (m_receiveBuffer.size() >= 3) {
                        quint8 byteCount = static_cast<quint8>(m_receiveBuffer.at(2));
                        int expectedSize = 3 + byteCount + 2;  // 地址+功能码+字节数 + 数据 + CRC
                        if (m_receiveBuffer.size() >= expectedSize) {
                            break;
                        }
                    }
                }
            }
        }
    }

    m_responseTimer->stop();
    *response = m_receiveBuffer;
    return 0;
}

QByteArray ModbusClient::buildReadRequest(quint8 slaveAddr, quint8 funcCode,
                                          quint16 startAddr, quint16 quantity)
{
    QByteArray frame;
    frame.append(static_cast<char>(slaveAddr));
    frame.append(static_cast<char>(funcCode));
    frame.append(static_cast<char>((startAddr >> 8) & 0xFF));
    frame.append(static_cast<char>(startAddr & 0xFF));
    frame.append(static_cast<char>((quantity >> 8) & 0xFF));
    frame.append(static_cast<char>(quantity & 0xFF));
    quint16 crc = Crc16::calculate(frame);
    frame.append(static_cast<char>(crc & 0xFF));
    frame.append(static_cast<char>((crc >> 8) & 0xFF));
    return frame;
}

QByteArray ModbusClient::buildWriteSingleCoilRequest(quint8 slaveAddr, quint16 coilAddr,
                                                     bool value)
{
    QByteArray frame;
    frame.append(static_cast<char>(slaveAddr));
    frame.append(static_cast<char>(0x05));
    frame.append(static_cast<char>((coilAddr >> 8) & 0xFF));
    frame.append(static_cast<char>(coilAddr & 0xFF));
    frame.append(value ? static_cast<char>(0xFF) : static_cast<char>(0x00));
    frame.append(static_cast<char>(0x00));

    quint16 crc = Crc16::calculate(frame);
    frame.append(static_cast<char>(crc & 0xFF));
    frame.append(static_cast<char>((crc >> 8) & 0xFF));
    return frame;
}

QByteArray ModbusClient::buildWriteSingleRegisterRequest(quint8 slaveAddr, quint16 regAddr,
                                                         quint16 value)
{
    QByteArray frame;
    frame.append(static_cast<char>(slaveAddr));
    frame.append(static_cast<char>(0x06));
    frame.append(static_cast<char>((regAddr >> 8) & 0xFF));
    frame.append(static_cast<char>(regAddr & 0xFF));
    frame.append(static_cast<char>((value >> 8) & 0xFF));
    frame.append(static_cast<char>(value & 0xFF));

    quint16 crc = Crc16::calculate(frame);
    frame.append(static_cast<char>(crc & 0xFF));
    frame.append(static_cast<char>((crc >> 8) & 0xFF));
    return frame;
}

QByteArray ModbusClient::buildWriteMultipleRegistersRequest(quint8 slaveAddr, quint16 startAddr,
                                                            const QByteArray &data)
{
    quint16 quantity = data.size() / 2;
    quint8 byteCount = static_cast<quint8>(data.size());

    QByteArray frame;
    frame.append(static_cast<char>(slaveAddr));
    frame.append(static_cast<char>(0x10));
    frame.append(static_cast<char>((startAddr >> 8) & 0xFF));
    frame.append(static_cast<char>(startAddr & 0xFF));
    frame.append(static_cast<char>((quantity >> 8) & 0xFF));
    frame.append(static_cast<char>(quantity & 0xFF));
    frame.append(static_cast<char>(byteCount));
    frame.append(data);

    quint16 crc = Crc16::calculate(frame);
    frame.append(static_cast<char>(crc & 0xFF));
    frame.append(static_cast<char>((crc >> 8) & 0xFF));
    return frame;
}

int ModbusClient::readCoils(quint8 slaveAddr, quint16 startAddr,
                            quint16 quantity, QByteArray *response)
{
    QByteArray request = buildReadRequest(slaveAddr, 0x01, startAddr, quantity);
    int ret = sendAndWait(request, response, 1000);
    if (ret < 0)
        return ret;

    if (!Crc16::verify(*response)) {
        emit errorOccurred("CRC校验失败");
        return -3;
    }

    quint8 funcCode = static_cast<quint8>(response->at(1));
    if (funcCode == (0x01 | 0x80)) {
        quint8 exceptionCode = static_cast<quint8>(response->at(2));
        emit errorOccurred(QString("从站异常: 功能码=0x01, 异常码=0x%1")
                           .arg(exceptionCode, 2, 16, QChar('0')));
        return -4;
    }

    return ret;
}

int ModbusClient::readDiscreteInputs(quint8 slaveAddr, quint16 startAddr,
                                     quint16 quantity, QByteArray *response)
{
    QByteArray request = buildReadRequest(slaveAddr, 0x02, startAddr, quantity);
    int ret = sendAndWait(request, response, 1000);
    if (ret < 0)
        return ret;

    if (!Crc16::verify(*response)) {
        emit errorOccurred("CRC校验失败");
        return -3;
    }

    quint8 funcCode = static_cast<quint8>(response->at(1));
    if (funcCode == (0x02 | 0x80)) {
        quint8 exceptionCode = static_cast<quint8>(response->at(2));
        emit errorOccurred(QString("从站异常: 功能码=0x02, 异常码=0x%1")
                           .arg(exceptionCode, 2, 16, QChar('0')));
        return -4;
    }

    return ret;
}

int ModbusClient::readHoldingRegisters(quint8 slaveAddr, quint16 startAddr,
                                       quint16 quantity, QByteArray *response)
{
    QByteArray request = buildReadRequest(slaveAddr, 0x03, startAddr, quantity);
    int ret = sendAndWait(request, response, 1000);
    if (ret < 0)
        return ret;

    if (!Crc16::verify(*response)) {
        emit errorOccurred("CRC校验失败");
        return -3;
    }

    quint8 funcCode = static_cast<quint8>(response->at(1));
    if (funcCode == (0x03 | 0x80)) {
        quint8 exceptionCode = static_cast<quint8>(response->at(2));
        emit errorOccurred(QString("从站异常: 功能码=0x03, 异常码=0x%1")
                           .arg(exceptionCode, 2, 16, QChar('0')));
        return -4;
    }

    return ret;
}

int ModbusClient::readInputRegisters(quint8 slaveAddr, quint16 startAddr,
                                     quint16 quantity, QByteArray *response)
{
    QByteArray request = buildReadRequest(slaveAddr, 0x04, startAddr, quantity);
    int ret = sendAndWait(request, response, 1000);
    if (ret < 0)
        return ret;

    if (!Crc16::verify(*response)) {
        emit errorOccurred("CRC校验失败");
        return -3;
    }

    quint8 funcCode = static_cast<quint8>(response->at(1));
    if (funcCode == (0x04 | 0x80)) {
        quint8 exceptionCode = static_cast<quint8>(response->at(2));
        emit errorOccurred(QString("从站异常: 功能码=0x04, 异常码=0x%1")
                           .arg(exceptionCode, 2, 16, QChar('0')));
        return -4;
    }

    return ret;
}

int ModbusClient::writeSingleCoil(quint8 slaveAddr, quint16 coilAddr,
                                  bool value, QByteArray *response)
{
    QByteArray request = buildWriteSingleCoilRequest(slaveAddr, coilAddr, value);
    int ret = sendAndWait(request, response, 1000);
    if (ret < 0)
        return ret;

    if (!Crc16::verify(*response)) {
        emit errorOccurred("CRC校验失败");
        return -3;
    }

    quint8 funcCode = static_cast<quint8>(response->at(1));
    if (funcCode == (0x05 | 0x80)) {
        quint8 exceptionCode = static_cast<quint8>(response->at(2));
        emit errorOccurred(QString("从站异常: 功能码=0x05, 异常码=0x%1")
                           .arg(exceptionCode, 2, 16, QChar('0')));
        return -4;
    }

    return ret;
}

int ModbusClient::writeSingleRegister(quint8 slaveAddr, quint16 regAddr,
                                      quint16 value, QByteArray *response)
{
    QByteArray request = buildWriteSingleRegisterRequest(slaveAddr, regAddr, value);
    int ret = sendAndWait(request, response, 1000);
    if (ret < 0)
        return ret;

    if (!Crc16::verify(*response)) {
        emit errorOccurred("CRC校验失败");
        return -3;
    }

    quint8 funcCode = static_cast<quint8>(response->at(1));
    if (funcCode == (0x06 | 0x80)) {
        quint8 exceptionCode = static_cast<quint8>(response->at(2));
        emit errorOccurred(QString("从站异常: 功能码=0x06, 异常码=0x%1")
                           .arg(exceptionCode, 2, 16, QChar('0')));
        return -4;
    }

    return ret;
}

int ModbusClient::writeMultipleRegisters(quint8 slaveAddr, quint16 startAddr,
                                         const QByteArray &data, QByteArray *response)
{
    QByteArray request = buildWriteMultipleRegistersRequest(slaveAddr, startAddr, data);
    int ret = sendAndWait(request, response, 1000);
    if (ret < 0)
        return ret;

    if (!Crc16::verify(*response)) {
        emit errorOccurred("CRC校验失败");
        return -3;
    }

    quint8 funcCode = static_cast<quint8>(response->at(1));
    if (funcCode == (0x10 | 0x80)) {
        quint8 exceptionCode = static_cast<quint8>(response->at(2));
        emit errorOccurred(QString("从站异常: 功能码=0x10, 异常码=0x%1")
                           .arg(exceptionCode, 2, 16, QChar('0')));
        return -4;
    }

    return ret;
}

QList<quint8> ModbusClient::scanSlaves(quint8 startAddr, quint8 endAddr)
{
    QList<quint8> foundSlaves;
    QByteArray response;

    for (quint8 addr = startAddr; addr <= endAddr; addr++) {
        QByteArray request = buildReadRequest(addr, 0x03, 0, 1);
        int ret = sendAndWait(request, &response, 200);
        if (ret == 0 && Crc16::verify(response)) {
            foundSlaves.append(addr);
        }
    }

    return foundSlaves;
}

int ModbusClient::sendRawData(const QByteArray &data, QByteArray *response, int timeoutMs)
{
    return sendAndWait(data, response, timeoutMs);
}
