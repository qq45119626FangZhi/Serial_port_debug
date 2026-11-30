#include "mqtt_page.h"
#include "ui_mqtt_page.h"

#include "mqtt_client.h"

#include <QDateTime>

namespace {

QString formatHex(const QByteArray &data)
{
    return QString::fromLatin1(data.toHex(' ')).toUpper();
}

} // namespace

MqttPage::MqttPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MqttPage)
    , m_client(new MqttClient(this))
{
    ui->setupUi(this);
    ui->log_output_browser->document()->setMaximumBlockCount(2000);

    connect(m_client, &MqttClient::brokerConnected, this, &MqttPage::onBrokerConnected);
    connect(m_client, &MqttClient::brokerDisconnected, this, &MqttPage::onBrokerDisconnected);
    connect(m_client, &MqttClient::brokerError, this, &MqttPage::onBrokerError);
    connect(m_client, &MqttClient::topicSubscribed, this, &MqttPage::onTopicSubscribed);
    connect(m_client, &MqttClient::topicUnsubscribed, this, &MqttPage::onTopicUnsubscribed);
    connect(m_client, &MqttClient::messageReceived, this, &MqttPage::onMessageReceived);

    connect(ui->topic_lineEdit, &QLineEdit::returnPressed, ui->subscribe_pushButton, &QPushButton::click);
    connect(ui->pubPayload_lineEdit, &QLineEdit::returnPressed, ui->publish_pushButton, &QPushButton::click);

    updateConnectionState();
}

MqttPage::~MqttPage()
{
    delete ui;
}

void MqttPage::updateConnectionState()
{
    const bool connected = m_client->isConnected();
    ui->connect_pushButton->setEnabled(!connected);
    ui->connect_pushButton->setText(connected ? "已连接" : "连接");
    ui->disconnect_pushButton->setEnabled(connected);
    ui->subscribe_pushButton->setEnabled(connected);
    ui->unsubscribe_pushButton->setEnabled(connected);
    ui->publish_pushButton->setEnabled(connected);
    ui->topic_lineEdit->setEnabled(connected);
    ui->pubTopic_lineEdit->setEnabled(connected);
    ui->pubPayload_lineEdit->setEnabled(connected);
    ui->qos_comboBox->setEnabled(connected);
    ui->pubQos_comboBox->setEnabled(connected);

    if (connected) {
        ui->status_label->setText(
            QString("已连接: %1:%2").arg(m_host).arg(m_port));
    } else {
        ui->status_label->setText("未连接");
    }
}

void MqttPage::on_connect_pushButton_clicked()
{
    const QString host = ui->broker_lineEdit->text().trimmed();
    if (host.isEmpty()) {
        appendLog("请先填写服务器地址");
        return;
    }
    const int port = ui->port_spinBox->value();
    const QString clientId = ui->clientId_lineEdit->text().trimmed();
    const QString username = ui->username_lineEdit->text().trimmed();
    const QString password = ui->password_lineEdit->text();

    m_host = host;
    m_port = quint16(port);
    appendLog(QString("正在连接 %1:%2 ...").arg(host).arg(port));
    m_client->connectToBroker(host, quint16(port), clientId, username, password);
    updateConnectionState();
}

void MqttPage::on_disconnect_pushButton_clicked()
{
    appendLog("正在断开连接");
    m_client->disconnectFromBroker();
}

void MqttPage::on_subscribe_pushButton_clicked()
{
    const QString topic = ui->topic_lineEdit->text().trimmed();
    if (topic.isEmpty()) {
        appendLog("订阅主题不能为空");
        return;
    }
    const quint8 qos = quint8(ui->qos_comboBox->currentIndex());
    appendLog(QString("订阅主题：%1 (QoS %2)").arg(topic).arg(qos));
    m_client->subscribe(topic, qos);
}

void MqttPage::on_unsubscribe_pushButton_clicked()
{
    const QString topic = ui->topic_lineEdit->text().trimmed();
    if (topic.isEmpty()) {
        appendLog("取消订阅主题不能为空");
        return;
    }
    appendLog(QString("取消订阅主题：%1").arg(topic));
    m_client->unsubscribe(topic);
}

void MqttPage::on_publish_pushButton_clicked()
{
    const QString topic = ui->pubTopic_lineEdit->text().trimmed();
    if (topic.isEmpty()) {
        appendLog("发布主题不能为空");
        return;
    }
    const QByteArray payload = ui->pubPayload_lineEdit->text().toUtf8();
    const quint8 qos = quint8(ui->pubQos_comboBox->currentIndex());
    appendDataLog(false, topic, payload);
    m_client->publish(topic, payload, qos, false);
}

void MqttPage::on_clear_pushButton_clicked()
{
    m_logEntries.clear();
    ui->log_output_browser->clear();
}

void MqttPage::on_topic_lineEdit_returnPressed()
{
    on_subscribe_pushButton_clicked();
}

void MqttPage::on_pubPayload_lineEdit_returnPressed()
{
    on_publish_pushButton_clicked();
}

void MqttPage::on_hex_checkBox_toggled(bool checked)
{
    Q_UNUSED(checked);
    renderLog();
}

void MqttPage::on_rx_checkBox_toggled(bool checked)
{
    Q_UNUSED(checked);
    renderLog();
}

void MqttPage::on_tx_checkBox_toggled(bool checked)
{
    Q_UNUSED(checked);
    renderLog();
}

void MqttPage::onBrokerConnected()
{
    appendLog("连接成功");
    updateConnectionState();
}

void MqttPage::onBrokerDisconnected()
{
    appendLog("已断开连接");
    updateConnectionState();
}

void MqttPage::onBrokerError(const QString &message)
{
    appendLog(QString("错误：%1").arg(message));
    updateConnectionState();
}

void MqttPage::onTopicSubscribed(const QString &topic, quint8 grantedQos)
{
    appendLog(QString("订阅成功：%1 (QoS %2)").arg(topic).arg(grantedQos));
}

void MqttPage::onTopicUnsubscribed(const QString &topic)
{
    appendLog(QString("已退订：%1").arg(topic));
}

void MqttPage::onMessageReceived(const QString &topic, const QByteArray &payload, quint8 qos)
{
    appendDataLog(true, topic, payload);
    Q_UNUSED(qos);
}

bool MqttPage::isEntryVisible(const MqttLogEntry &entry) const
{
    if (entry.type == MqttLogEntry::Rx) {
        return ui->rx_checkBox->isChecked();
    }
    if (entry.type == MqttLogEntry::Tx) {
        return ui->tx_checkBox->isChecked();
    }
    return true;
}

void MqttPage::appendEntryToBrowser(const MqttLogEntry &entry)
{
    QString content;
    if (entry.type == MqttLogEntry::System) {
        content = entry.text;
    } else {
        const QString dir = entry.type == MqttLogEntry::Rx ? "接收" : "发送";
        QString dataView;
        if (ui->hex_checkBox->isChecked()) {
            dataView = entry.data.isEmpty() ? QString()
                                            : formatHex(entry.data);
        } else {
            const QString text = QString::fromUtf8(entry.data);
            dataView = text.contains(QChar(0xFFFD)) ? QString::fromLocal8Bit(entry.data)
                                                    : text;
        }
        content = QString("%1 [%2]").arg(dir, entry.topic);
        if (!dataView.isEmpty()) {
            content += QString("：%1").arg(dataView);
        }
    }
    ui->log_output_browser->append(QString("[%1] %2").arg(entry.time, content));
}

void MqttPage::appendEntry(const MqttLogEntry &entry)
{
    m_logEntries.append(entry);
    if (m_logEntries.size() > 2000) {
        m_logEntries.removeFirst();
    }
    if (isEntryVisible(entry)) {
        appendEntryToBrowser(entry);
    }
}

void MqttPage::appendLog(const QString &text)
{
    MqttLogEntry entry;
    entry.type = MqttLogEntry::System;
    entry.time = QDateTime::currentDateTime().toString("HH:mm:ss");
    entry.text = text;
    appendEntry(entry);
}

void MqttPage::appendDataLog(bool isRx, const QString &topic, const QByteArray &data)
{
    MqttLogEntry entry;
    entry.type = isRx ? MqttLogEntry::Rx : MqttLogEntry::Tx;
    entry.time = QDateTime::currentDateTime().toString("HH:mm:ss");
    entry.topic = topic;
    entry.data = data;
    appendEntry(entry);
}

void MqttPage::renderLog()
{
    ui->log_output_browser->clear();
    for (const MqttLogEntry &entry : m_logEntries) {
        if (isEntryVisible(entry)) {
            appendEntryToBrowser(entry);
        }
    }
}