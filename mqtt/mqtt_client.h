#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>

class QTcpSocket;
class QTimer;

class MqttClient : public QObject
{
    Q_OBJECT

public:
    explicit MqttClient(QObject *parent = nullptr);
    ~MqttClient() override;

    bool isConnected() const { return m_sessionActive; }

public slots:
    void connectToBroker(const QString &host, quint16 port, const QString &clientId,
                         const QString &username, const QString &password,
                         quint16 keepAlive = 60);
    void disconnectFromBroker();
    void subscribe(const QString &topic, quint8 qos);
    void unsubscribe(const QString &topic);
    void publish(const QString &topic, const QByteArray &payload, quint8 qos, bool retain = false);

signals:
    void brokerConnected();
    void brokerDisconnected();
    void brokerError(const QString &message);
    void topicSubscribed(const QString &topic, quint8 grantedQos);
    void topicUnsubscribed(const QString &topic);
    void messageReceived(const QString &topic, const QByteArray &payload, quint8 qos);

private slots:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError();
    void onReadyRead();
    void onPingTimeout();

private:
    void sendPacket(quint8 firstByte, const QByteArray &body);
    void processPacket(quint8 firstByte, const QByteArray &body);
    quint16 nextPacketId();
    void resetState();

    QTcpSocket *m_socket;
    QTimer *m_pingTimer;
    QByteArray m_rxBuffer;
    bool m_sessionActive;
    bool m_userDisconnect;
    QString m_host;
    quint16 m_port;
    QString m_clientId;
    QString m_username;
    QString m_password;
    quint16 m_keepAlive;
    quint16 m_lastPacketId;

    QHash<quint16, QString> m_pendingSubscriptions;
    QSet<quint16> m_pendingPublishAck;
    QSet<quint16> m_pendingPublishRec;
    QSet<quint16> m_pendingPublishRel;
    QHash<quint16, QString> m_pendingTopics;
};

#endif // MQTT_CLIENT_H