#ifndef MQTT_PAGE_H
#define MQTT_PAGE_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class MqttPage;
}
QT_END_NAMESPACE

class MqttClient;

struct MqttLogEntry {
    enum Type { System, Rx, Tx };
    Type type = System;
    QString time;
    QString text;
    QString topic;
    QByteArray data;
};

class MqttPage : public QWidget
{
    Q_OBJECT

public:
    explicit MqttPage(QWidget *parent = nullptr);
    ~MqttPage() override;

private slots:
    void on_connect_pushButton_clicked();
    void on_disconnect_pushButton_clicked();
    void on_subscribe_pushButton_clicked();
    void on_unsubscribe_pushButton_clicked();
    void on_publish_pushButton_clicked();
    void on_clear_pushButton_clicked();
    void on_hex_checkBox_toggled(bool checked);
    void on_rx_checkBox_toggled(bool checked);
    void on_tx_checkBox_toggled(bool checked);
    void on_topic_lineEdit_returnPressed();
    void on_pubPayload_lineEdit_returnPressed();

    void onBrokerConnected();
    void onBrokerDisconnected();
    void onBrokerError(const QString &message);
    void onTopicSubscribed(const QString &topic, quint8 grantedQos);
    void onTopicUnsubscribed(const QString &topic);
    void onMessageReceived(const QString &topic, const QByteArray &payload, quint8 qos);

private:
    void updateConnectionState();
    void appendLog(const QString &text);
    void appendDataLog(bool isRx, const QString &topic, const QByteArray &data);
    void appendEntry(const MqttLogEntry &entry);
    void appendEntryToBrowser(const MqttLogEntry &entry);
    bool isEntryVisible(const MqttLogEntry &entry) const;
    void renderLog();

    Ui::MqttPage *ui;
    MqttClient *m_client;
    QString m_host;
    quint16 m_port;
    QList<MqttLogEntry> m_logEntries;
};

#endif // MQTT_PAGE_H