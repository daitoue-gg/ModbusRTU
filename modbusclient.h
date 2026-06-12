#ifndef MODBUSCLIENT_H
#define MODBUSCLIENT_H

#include <QObject>
#include <QSerialPort>
#include <QTimer>
#include <QByteArray>
#include <QList>

class ModbusClient : public QObject
{
    Q_OBJECT

public:
    explicit ModbusClient(QObject *parent = nullptr);
    ~ModbusClient();

    // 打开串口并初始化参数
    bool openPort(const QString &portName, qint32 baudRate,
                  QSerialPort::DataBits dataBits,
                  QSerialPort::StopBits stopBits,
                  QSerialPort::Parity parity);
    // 关闭串口
    void closePort();

    bool isOpen() const;
    QString errorString() const;
    QSerialPort *serialPort() const;

    int readCoils(quint8 slaveAddr, quint16 startAddr,
                  quint16 quantity, QByteArray *response);
    int readDiscreteInputs(quint8 slaveAddr, quint16 startAddr,
                           quint16 quantity, QByteArray *response);
    int readHoldingRegisters(quint8 slaveAddr, quint16 startAddr,
                             quint16 quantity, QByteArray *response);
    int readInputRegisters(quint8 slaveAddr, quint16 startAddr,
                           quint16 quantity, QByteArray *response);

    int writeSingleCoil(quint8 slaveAddr, quint16 coilAddr,
                        bool value, QByteArray *response);
    int writeSingleRegister(quint8 slaveAddr, quint16 regAddr,
                            quint16 value, QByteArray *response);
    int writeMultipleRegisters(quint8 slaveAddr, quint16 startAddr,
                               const QByteArray &data, QByteArray *response);

    QList<quint8> scanSlaves(quint8 startAddr = 1, quint8 endAddr = 247);

    int sendRawData(const QByteArray &data, QByteArray *response, int timeoutMs = 1000);

    static quint16 calculateCRC(const QByteArray &frame);
    static bool verifyCRC(const QByteArray &frame);

    // 帧构建（公开，供UI层记录日志使用）
    static QByteArray buildReadRequest(quint8 slaveAddr, quint8 funcCode,
                                       quint16 startAddr, quint16 quantity);
    static QByteArray buildWriteSingleRegisterRequest(quint8 slaveAddr, quint16 regAddr,
                                                      quint16 value);
    static QByteArray buildWriteMultipleRegistersRequest(quint8 slaveAddr, quint16 startAddr,
                                                         const QByteArray &data);

signals:
    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &error);

private:
    QSerialPort *m_serialPort;
    QTimer *m_responseTimer;
    QByteArray m_receiveBuffer;
    bool m_timedOut;

    int sendAndWait(const QByteArray &request, QByteArray *response,
                    int timeoutMs = 1000);
    QByteArray buildWriteSingleCoilRequest(quint8 slaveAddr, quint16 coilAddr,
                                           bool value);
};

#endif // MODBUSCLIENT_H
