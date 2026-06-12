#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>
#include <QSerialPort>
#include <QTimer>
#include "modbusclient.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget
{
    Q_OBJECT

public:
    Widget(QWidget *parent = nullptr);
    ~Widget();

private slots:
    void on_btnSerialPottOpen_clicked();

    void on_btnSerialPottClose_clicked();

    void on_pushButton_2_clicked();

    void on_pushButton_clicked();

    void on_btnReadReg_clicked();

    void on_btnWriteReg_clicked();

    void on_btnWriteMultiReg_clicked();

    void on_btnClearRegData_clicked();

    void onModbusError(const QString &error);

private:
    Ui::Widget *ui;

    ModbusClient *m_modbusClient;

    void initSerialPortUI();
    QSerialPort::Parity parityFromString(const QString &str);
    QSerialPort::DataBits dataBitsFromString(const QString &str);
    QSerialPort::StopBits stopBitsFromString(const QString &str);

    void logFrame(const QString &direction, const QByteArray &frame);
    void parseAndDisplayRegisters(const QByteArray &response, quint16 startAddr);

    quint8 currentFuncCode() const;
};

#endif // WIDGET_H
