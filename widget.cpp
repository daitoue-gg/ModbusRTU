#include "widget.h"
#include <QSerialPortInfo>
#include <QMessageBox>
#include <QDateTime>
#include <QRegularExpression>
#include "ui_widget.h"

Widget::Widget(QWidget *parent): QWidget(parent), ui(new Ui::Widget)
{
    ui->setupUi(this);

    m_modbusClient = new ModbusClient(this);

    ui->btnSerialPottClose->setEnabled(false);

    ui->RecRBtnHEX->setChecked(true);
    ui->RecRBtnText->setChecked(false);

    initSerialPortUI();

    connect(m_modbusClient, &ModbusClient::errorOccurred,
            this, &Widget::onModbusError);
}

Widget::~Widget()
{
    delete ui;
}

void Widget::initSerialPortUI()
{
    // 初始化串口
    QList<QSerialPortInfo> list = QSerialPortInfo::availablePorts();
    if (list.size() == 0)
    {
        // 不弹窗，只在界面上体现
    }
    for (auto &x : list)
    {
        ui->comSerialPort->addItem(x.portName());
    }

    ui->comBaudRate->addItem("9600");
    ui->comBaudRate->addItem("19200");
    ui->comBaudRate->addItem("38400");
    ui->comBaudRate->addItem("57600");
    ui->comBaudRate->addItem("115200");

    ui->comDataBits->addItem("8");
    ui->comDataBits->addItem("7");
    ui->comDataBits->addItem("6");
    ui->comDataBits->addItem("5");

    ui->comParity->addItem("None");
    ui->comParity->addItem("Odd");
    ui->comParity->addItem("Even");
    ui->comParity->addItem("Mark");

    ui->comStopBits->addItem("1");
    ui->comStopBits->addItem("1.5");
    ui->comStopBits->addItem("2");
}

QSerialPort::Parity Widget::parityFromString(const QString &str)
{
    // 获取校验位
    if (str == "Odd")  return QSerialPort::OddParity;
    if (str == "Even") return QSerialPort::EvenParity;
    if (str == "Mark") return QSerialPort::MarkParity;
    return QSerialPort::NoParity;
}

QSerialPort::DataBits Widget::dataBitsFromString(const QString &str)
{
    // 获取数据位
    if (str == "7") return QSerialPort::Data7;
    if (str == "6") return QSerialPort::Data6;
    if (str == "5") return QSerialPort::Data5;
    return QSerialPort::Data8;
}

QSerialPort::StopBits Widget::stopBitsFromString(const QString &str)
{
    // 获取停止位
    if (str == "1.5") return QSerialPort::OneAndHalfStop;
    if (str == "2")   return QSerialPort::TwoStop;
    return QSerialPort::OneStop;
}

quint8 Widget::currentFuncCode() const
{
    // 获取功能码
    int index = ui->cmbFuncCode->currentIndex();
    switch (index) {
    case 0: return 0x01;
    case 1: return 0x02;
    case 2: return 0x03;
    case 3: return 0x04;
    default: return 0x03;
    }
}

void Widget::logFrame(const QString &direction, const QByteArray &frame)
{
    // 日志
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
    QString hexStr = frame.toHex(' ').toUpper();
    ui->editRec->appendPlainText(QString("[%1] %2: %3")
                                 .arg(timestamp, direction, hexStr));
}

void Widget::parseAndDisplayRegisters(const QByteArray &response, quint16 startAddr)
{
    // 解析数据
    if (response.size() < 4)
        return;

    quint8 slaveAddr = static_cast<quint8>(response.at(0));
    quint8 funcCode = static_cast<quint8>(response.at(1));

    if (funcCode & 0x80)
        return;

    if (funcCode == 0x01 || funcCode == 0x02) {
        // 线圈/离散输入：按位解析
        quint8 byteCount = static_cast<quint8>(response.at(2));
        QByteArray data = response.mid(3, byteCount);
        QStringList values;
        for (int i = 0; i < byteCount; ++i) {
            quint8 byte = static_cast<quint8>(data.at(i));
            for (int bit = 0; bit < 8; ++bit) {
                quint16 addr = startAddr + i * 8 + bit;
                values.append(QString("线圈[%1] = %2")
                              .arg(addr)
                              .arg((byte >> bit) & 0x01 ? "ON" : "OFF"));
            }
        }
        ui->editRegData->appendPlainText(
            QString("--- 从站=%1, 功能码=%2 ---")
            .arg(slaveAddr).arg(QString("0x%1").arg(funcCode, 2, 16, QChar('0'))));
        for (const QString &v : values)
            ui->editRegData->appendPlainText(v);
    } else if (funcCode == 0x03 || funcCode == 0x04) {
        // 保持寄存器/输入寄存器：按16位字解析
        quint8 byteCount = static_cast<quint8>(response.at(2));
        QByteArray data = response.mid(3, byteCount);
        ui->editRegData->appendPlainText(
            QString("--- 从站=%1, 功能码=%2, 起始地址=%3 ---")
            .arg(slaveAddr)
            .arg(QString("0x%1").arg(funcCode, 2, 16, QChar('0')))
            .arg(startAddr));

        for (int i = 0; i + 1 < data.size(); i += 2) {
            quint16 value = (static_cast<quint8>(data.at(i)) << 8)
                          |  static_cast<quint8>(data.at(i + 1));
            quint16 addr = startAddr + i / 2;
            ui->editRegData->appendPlainText(
                QString("寄存器[%1] = %2 (0x%3)")
                .arg(addr).arg(value)
                .arg(value, 4, 16, QChar('0')));
        }
    } else if (funcCode == 0x06) {
        // 写单个寄存器响应
        quint16 addr = (static_cast<quint8>(response.at(2)) << 8)
                     |  static_cast<quint8>(response.at(3));
        quint16 value = (static_cast<quint8>(response.at(4)) << 8)
                      |  static_cast<quint8>(response.at(5));
        ui->editRegData->appendPlainText(
            QString("--- 写入成功 ---"));
        ui->editRegData->appendPlainText(
            QString("寄存器[%1] = %2 (0x%3)")
            .arg(addr).arg(value)
            .arg(value, 4, 16, QChar('0')));
    } else if (funcCode == 0x10) {
        // 写多个寄存器响应
        quint16 addr = (static_cast<quint8>(response.at(2)) << 8)
                     |  static_cast<quint8>(response.at(3));
        quint16 quantity = (static_cast<quint8>(response.at(4)) << 8)
                         |  static_cast<quint8>(response.at(5));
        ui->editRegData->appendPlainText(
            QString("--- 批量写入成功: 起始地址=%1, 数量=%2 ---")
            .arg(addr).arg(quantity));
    }
}

void Widget::on_btnSerialPottOpen_clicked()
{
    // 打开串口按钮
    QString portName = ui->comSerialPort->currentText();
    qint32 baudRate = ui->comBaudRate->currentText().toInt();
    QSerialPort::Parity parity = parityFromString(ui->comParity->currentText());
    QSerialPort::DataBits dataBits = dataBitsFromString(ui->comDataBits->currentText());
    QSerialPort::StopBits stopBits = stopBitsFromString(ui->comStopBits->currentText());

    if (m_modbusClient->openPort(portName, baudRate, dataBits, stopBits, parity))
    {
        QMessageBox::information(this, "提示", "串口打开成功");
        ui->btnSerialPottOpen->setEnabled(false);
        ui->btnSerialPottClose->setEnabled(true);
    }
    else
    {
        QMessageBox::warning(this, "警告", "串口打开失败: " + m_modbusClient->errorString());
    }
}

void Widget::on_btnSerialPottClose_clicked()
{
    // 关闭串口按钮
    m_modbusClient->closePort();
    ui->btnSerialPottOpen->setEnabled(true);
    ui->btnSerialPottClose->setEnabled(false);
}

void Widget::on_pushButton_2_clicked()
{
    // 发送按钮
    if (!m_modbusClient->isOpen())
    {
        QMessageBox::warning(this, "警告", "串口未打开");
        return;
    }

    QString sendStr = ui->editSend->toPlainText().trimmed();
    if (sendStr.isEmpty())
    {
        QMessageBox::warning(this, "警告", "发送数据为空");
        return;
    }

    // 解析十六进制字符串
    QStringList byteList = sendStr.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    QByteArray data;
    for (const QString &byteStr : byteList)
    {
        bool ok;
        quint8 byte = byteStr.toUInt(&ok, 16);
        if (!ok)
        {
            QMessageBox::warning(this, "警告", QString("无效的十六进制: %1").arg(byteStr));
            return;
        }
        data.append(static_cast<char>(byte));
    }

    QByteArray response;
    int timeoutMs = ui->spinTimeout->value();
    int ret = m_modbusClient->sendRawData(data, &response, timeoutMs);

    logFrame("TX", data);

    if (ret == 0)
    {
        logFrame("RX", response);
        if (ui->RecRBtnText->isChecked())
        {
            QString textStr = QString::fromUtf8(response);
            ui->editRec->appendPlainText(QString("[解析-文本] %1").arg(textStr));
        }
    }
    else
    {
        ui->editRec->appendPlainText(QString("[错误] 通信失败, 错误码=%1").arg(ret));
    }

    ui->editSend->clear();
}

void Widget::on_pushButton_clicked()
{
    ui->editRec->clear();
}

void Widget::on_btnReadReg_clicked()
{
    // 读取按钮
    if (!m_modbusClient->isOpen())
    {
        QMessageBox::warning(this, "警告", "串口未打开");
        return;
    }


    quint8 slaveAddr = static_cast<quint8>(ui->spinSlaveAddr->value());
    quint8 funcCode = currentFuncCode();
    quint16 startAddr = static_cast<quint16>(ui->spinStartAddr->value());
    quint16 quantity = static_cast<quint16>(ui->spinQuantity->value());
    int timeoutMs = ui->spinTimeout->value();

    QByteArray response;
    int ret = -1;

    switch (funcCode) {
    case 0x01:
    {
        QByteArray request = ModbusClient::buildReadRequest(slaveAddr, 0x01, startAddr, quantity);
        logFrame("TX", request);
        ret = m_modbusClient->readCoils(slaveAddr, startAddr, quantity, &response);
        break;
    }
    case 0x02:
    {
        QByteArray request = ModbusClient::buildReadRequest(slaveAddr, 0x02, startAddr, quantity);
        logFrame("TX", request);
        ret = m_modbusClient->readDiscreteInputs(slaveAddr, startAddr, quantity, &response);
        break;
    }
    case 0x03:
    {
        QByteArray request = ModbusClient::buildReadRequest(slaveAddr, 0x03, startAddr, quantity);
        logFrame("TX", request);
        ret = m_modbusClient->readHoldingRegisters(slaveAddr, startAddr, quantity, &response);
        break;
    }
    case 0x04:
    {
        QByteArray request = ModbusClient::buildReadRequest(slaveAddr, 0x04, startAddr, quantity);
        logFrame("TX", request);
        ret = m_modbusClient->readInputRegisters(slaveAddr, startAddr, quantity, &response);
        break;
    }
    }

    if (ret == 0)
    {
        logFrame("RX", response);
        parseAndDisplayRegisters(response, startAddr);
    }
    else
    {
        ui->editRec->appendPlainText(QString("[错误] 读取失败, 错误码=%1").arg(ret));
    }
}

void Widget::on_btnWriteReg_clicked()
{
    if (!m_modbusClient->isOpen())
    {
        QMessageBox::warning(this, "警告", "串口未打开");
        return;
    }

    quint8 slaveAddr = static_cast<quint8>(ui->spinSlaveAddr->value());
    quint16 regAddr = static_cast<quint16>(ui->spinWriteAddr->value());
    quint16 value = static_cast<quint16>(ui->spinWriteValue->value());

    QByteArray request = ModbusClient::buildWriteSingleRegisterRequest(slaveAddr, regAddr, value);
    logFrame("TX", request);

    QByteArray response;
    int ret = m_modbusClient->writeSingleRegister(slaveAddr, regAddr, value, &response);

    if (ret == 0)
    {
        logFrame("RX", response);
        parseAndDisplayRegisters(response, regAddr);
    }
    else
    {
        ui->editRec->appendPlainText(QString("[错误] 写入失败, 错误码=%1").arg(ret));
    }
}

void Widget::on_btnWriteMultiReg_clicked()
{
    if (!m_modbusClient->isOpen())
    {
        QMessageBox::warning(this, "警告", "串口未打开");
        return;
    }

    // 多寄存器写入使用手动发送区的内容作为数据
    QString dataStr = ui->editSend->toPlainText().trimmed();
    if (dataStr.isEmpty())
    {
        QMessageBox::warning(this, "警告", "请在手动发送区输入要写入的寄存器数据（十六进制），每2字节为一个寄存器");
        return;
    }

    QStringList byteList = dataStr.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    QByteArray data;
    for (const QString &byteStr : byteList)
    {
        bool ok;
        quint8 byte = byteStr.toUInt(&ok, 16);
        if (!ok)
        {
            QMessageBox::warning(this, "警告", QString("无效的十六进制: %1").arg(byteStr));
            return;
        }
        data.append(static_cast<char>(byte));
    }

    if (data.size() % 2 != 0)
    {
        QMessageBox::warning(this, "警告", "寄存器数据必须是偶数个字节（每2字节=1个寄存器）");
        return;
    }

    quint8 slaveAddr = static_cast<quint8>(ui->spinSlaveAddr->value());
    quint16 startAddr = static_cast<quint16>(ui->spinWriteAddr->value());

    QByteArray request = ModbusClient::buildWriteMultipleRegistersRequest(slaveAddr, startAddr, data);
    logFrame("TX", request);

    QByteArray response;
    int ret = m_modbusClient->writeMultipleRegisters(slaveAddr, startAddr, data, &response);

    if (ret == 0)
    {
        logFrame("RX", response);
        parseAndDisplayRegisters(response, startAddr);
    }
    else
    {
        ui->editRec->appendPlainText(QString("[错误] 批量写入失败, 错误码=%1").arg(ret));
    }

    ui->editSend->clear();
}

void Widget::on_btnClearRegData_clicked()
{
    ui->editRegData->clear();
}

void Widget::onModbusError(const QString &error)
{
    ui->editRec->appendPlainText(QString("[Modbus错误] %1").arg(error));
}
