#ifndef SERIAL_PORT_PAGE_H
#define SERIAL_PORT_PAGE_H

#include <QByteArray>
#include <QList>
#include <QSerialPort>
#include <QString>
#include <QTimer>
#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class SerialPortPage;
}
QT_END_NAMESPACE

struct SerialLogEntry {
    enum Type { System, Rx, Tx };
    Type type = System;
    QString time;
    QString text;
    QByteArray data;
};

class SerialPortPage : public QWidget
{
    Q_OBJECT

public:
    explicit SerialPortPage(QWidget *parent = nullptr);
    ~SerialPortPage() override;

private slots:
    void on_refresh_pushButton_clicked();
    void on_open_pushButton_clicked();
    void on_send_pushButton_clicked();
    void on_clear_pushButton_clicked();
    void on_hex_checkBox_toggled(bool checked);
    void on_rx_checkBox_toggled(bool checked);
    void on_tx_checkBox_toggled(bool checked);
    void on_baud_comboBox_currentIndexChanged(int index);
    void on_data_bits_comboBox_currentIndexChanged(int index);
    void on_parity_comboBox_currentIndexChanged(int index);
    void on_stop_bits_comboBox_currentIndexChanged(int index);
    void on_input_lineEdit_returnPressed();
    void readSerialData();
    void onSerialError(QSerialPort::SerialPortError error);
    void flushRxBuffer();

private:
    void refreshPorts();
    bool ensurePortOpen();
    void closePort();
    void applySerialParams();
    void sendData();
    void updateStatusLabel();
    void appendLog(const QString &text);
    void appendDataLog(bool isRx, const QByteArray &data);
    void appendEntry(const SerialLogEntry &entry);
    void appendEntryToBrowser(const SerialLogEntry &entry);
    bool isEntryVisible(const SerialLogEntry &entry) const;
    void renderLog();

    Ui::SerialPortPage *ui;
    QSerialPort *m_serial;
    QByteArray m_rxBuffer;
    QTimer m_rxFlushTimer;
    QList<SerialLogEntry> m_logEntries;
};
#endif // SERIAL_PORT_PAGE_H