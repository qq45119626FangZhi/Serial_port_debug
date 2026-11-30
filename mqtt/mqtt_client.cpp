#include "mqtt_client.h"

#include <QTcpSocket>
#include <QTimer>

namespace {

// 编码 MQTT UTF-8 字符串（2 字节长度 + 数据）
QByteArray encodeUtfString(const QString &str)
{
    const QByteArray data = str.toUtf8();
    QByteArray out;
    out.append(char((data.size() >> 8) & 0xFF));
    out.append(char(data.size() & 0xFF));
    out.append(data);
    return out;
}

// 编码可变长度的剩余长度字段
QByteArray encodeRemainingLength(int length)
{
    QByteArray out;
    do {
        char digit = char(length % 128);
        length /= 128;
        if (length > 0) {
            digit = char(uchar(digit) | 0x80);
        }
        out.append(digit);
    } while (length > 0);
    return out;
}

} // namespace

MqttClient::MqttClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QTcpSocket(this))
    , m_pingTimer(new QTimer(this))
    , m_sessionActive(false)
    , m_userDisconnect(false)
    , m_keepAlive(60)
    , m_lastPacketId(0)
{
    m_pingTimer->setInterval(30000);
    connect(m_socket, &QTcpSocket::connected, this, &MqttClient::onSocketConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &MqttClient::onSocketDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &MqttClient::onSocketError);
    connect(m_socket, &QTcpSocket::readyRead, this, &MqttClient::onReadyRead);
    connect(m_pingTimer, &QTimer::timeout, this, &MqttClient::onPingTimeout);
}

MqttClient::~MqttClient()
{
    disconnectFromBroker();
}

void MqttClient::resetState()
{
    m_rxBuffer.clear();
    m_sessionActive = false;
    m_pingTimer->stop();
    m_pendingSubscriptions.clear();
    m_pendingPublishAck.clear();
    m_pendingPublishRec.clear();
    m_pendingPublishRel.clear();
    m_pendingTopics.clear();
}

void MqttClient::connectToBroker(const QString &host, quint16 port, const QString &clientId,
                                 const QString &username, const QString &password,
                                 quint16 keepAlive)
{
    resetState();
    m_userDisconnect = false;
    m_host = host;
    m_port = port;
    m_clientId = clientId.isEmpty() ? QString::fromUtf8("SerialDebugClient") : clientId;
    m_username = username;
    m_password = password;
    m_keepAlive = keepAlive;

    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }
    m_socket->connectToHost(host, port);
}

void MqttClient::disconnectFromBroker()
{
    m_userDisconnect = true;
    if (m_sessionActive) {
        m_pingTimer->stop();
        const QByteArray body = encodeRemainingLength(0);
        QByteArray packet;
        packet.append(char(0xE0));
        packet.append(body);
        m_socket->write(packet);
        m_socket->flush();
    }
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->disconnectFromHost();
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            m_socket->abort();
        }
    }
    resetState();
}

void MqttClient::onSocketConnected()
{
    // 构造 CONNECT 报文（MQTT 3.1.1）
    QByteArray variableHeader;
    variableHeader.append(encodeUtfString(QStringLiteral("MQTT")));
    variableHeader.append(char(0x04)); // 协议层级 3.1.1

    quint8 connectFlags = 0x02; // Clean Session
    if (!m_username.isEmpty()) {
        connectFlags |= 0x80;
    }
    if (!m_password.isEmpty()) {
        connectFlags |= 0x40;
    }
    variableHeader.append(char(connectFlags));
    variableHeader.append(char((m_keepAlive >> 8) & 0xFF));
    variableHeader.append(char(m_keepAlive & 0xFF));

    QByteArray payload;
    payload.append(encodeUtfString(m_clientId));
    if (!m_username.isEmpty()) {
        payload.append(encodeUtfString(m_username));
    }
    if (!m_password.isEmpty()) {
        payload.append(encodeUtfString(m_password));
    }

    m_rxBuffer.clear();
    sendPacket(0x10, variableHeader + payload);
}

void MqttClient::onPingTimeout()
{
    if (m_sessionActive) {
        sendPacket(0xC0, QByteArray());
    }
}

void MqttClient::onSocketDisconnected()
{
    const bool wasUser = m_userDisconnect;
    resetState();
    if (wasUser) {
        emit brokerDisconnected();
    } else {
        emit brokerError(QString("与服务器 %1:%2 的连接已断开").arg(m_host).arg(m_port));
    }
}

void MqttClient::onSocketError()
{
    if (m_userDisconnect) {
        return;
    }
    if (m_socket->error() == QAbstractSocket::RemoteHostClosedError) {
        return; // handled by onSocketDisconnected
    }
    emit brokerError(QString("连接错误：%1").arg(m_socket->errorString()));
}

void MqttClient::sendPacket(quint8 firstByte, const QByteArray &body)
{
    QByteArray packet;
    packet.append(char(firstByte));
    packet.append(encodeRemainingLength(body.size()));
    packet.append(body);
    m_socket->write(packet);
}

quint16 MqttClient::nextPacketId()
{
    ++m_lastPacketId;
    if (m_lastPacketId == 0) {
        ++m_lastPacketId;
    }
    return m_lastPacketId;
}

void MqttClient::subscribe(const QString &topic, quint8 qos)
{
    if (!m_sessionActive) {
        emit brokerError("未连接到服务器，无法订阅");
        return;
    }
    const quint16 id = nextPacketId();
    m_pendingSubscriptions.insert(id, topic);

    QByteArray body;
    body.append(char((id >> 8) & 0xFF));
    body.append(char(id & 0xFF));
    body.append(encodeUtfString(topic));
    body.append(char(qos & 0x03));
    sendPacket(0x82, body);
}

void MqttClient::unsubscribe(const QString &topic)
{
    if (!m_sessionActive) {
        emit brokerError("未连接到服务器，无法取消订阅");
        return;
    }
    const quint16 id = nextPacketId();
    m_pendingSubscriptions.insert(id, topic);

    QByteArray body;
    body.append(char((id >> 8) & 0xFF));
    body.append(char(id & 0xFF));
    body.append(encodeUtfString(topic));
    sendPacket(0xA2, body);
}

void MqttClient::publish(const QString &topic, const QByteArray &payload, quint8 qos, bool retain)
{
    if (!m_sessionActive) {
        emit brokerError("未连接到服务器，无法发布");
        return;
    }

    quint8 flags = 0x30; // PUBLISH
    if (retain) {
        flags |= 0x01;
    }
    flags |= quint8((qos & 0x03) << 1);

    QByteArray body;
    body.append(encodeUtfString(topic));
    if (qos > 0) {
        const quint16 id = nextPacketId();
        body.append(char((id >> 8) & 0xFF));
        body.append(char(id & 0xFF));
        m_pendingTopics.insert(id, topic);
        if (qos == 1) {
            m_pendingPublishAck.insert(id);
        } else if (qos == 2) {
            m_pendingPublishRec.insert(id);
        }
    }
    body.append(payload);
    sendPacket(flags, body);
}

void MqttClient::onReadyRead()
{
    m_rxBuffer.append(m_socket->readAll());

    while (true) {
        if (m_rxBuffer.size() < 2) {
            return;
        }

        const quint8 firstByte = quint8(m_rxBuffer.at(0));
        int multiplier = 1;
        int remainingLength = 0;
        int pos = 1;
        bool complete = true;
        do {
            if (pos >= m_rxBuffer.size()) {
                complete = false;
                break;
            }
            const quint8 digit = quint8(m_rxBuffer.at(pos++));
            remainingLength += (digit & 0x7F) * multiplier;
            multiplier *= 128;
            if (multiplier > 128 * 128 * 128 * 128) {
                complete = false;
                break;
            }
            if ((digit & 0x80) == 0) {
                break;
            }
        } while (true);

        if (!complete || m_rxBuffer.size() < pos + remainingLength) {
            return;
        }

        const QByteArray body = m_rxBuffer.mid(pos, remainingLength);
        m_rxBuffer.remove(0, pos + remainingLength);
        processPacket(firstByte, body);
    }
}

void MqttClient::processPacket(quint8 firstByte, const QByteArray &body)
{
    switch (firstByte >> 4) {
    case 0x2: { // CONNACK
        if (body.size() < 2) {
            return;
        }
        const quint8 returnCode = quint8(body.at(1));
        if (returnCode == 0) {
            m_sessionActive = true;
            m_pingTimer->start(qMax<int>(3000, m_keepAlive * 1000 / 2));
            emit brokerConnected();
        } else {
            QString reason;
            switch (returnCode) {
            case 1: reason = "协议版本不被接受"; break;
            case 2: reason = "客户端标识符被拒绝"; break;
            case 3: reason = "服务器不可用"; break;
            case 4: reason = "用户名或密码错误"; break;
            case 5: reason = "未授权"; break;
            default: reason = QString("未知错误码 %1").arg(returnCode); break;
            }
            emit brokerError(QString("连接被拒绝：%1").arg(reason));
            m_socket->disconnectFromHost();
        }
        break;
    }
    case 0x3: { // PUBLISH
        const quint8 flags = firstByte & 0x0F;
        const quint8 qos = (flags >> 1) & 0x03;
        int pos = 0;
        if (body.size() < 2) {
            return;
        }
        const int topicLen = (quint8(body.at(0)) << 8) | quint8(body.at(1));
        pos += 2;
        if (body.size() < pos + topicLen) {
            return;
        }
        const QString topic = QString::fromUtf8(body.mid(pos, topicLen));
        pos += topicLen;

        quint16 id = 0;
        if (qos > 0) {
            if (body.size() < pos + 2) {
                return;
            }
            id = (quint16(quint8(body.at(pos))) << 8) | quint8(body.at(pos + 1));
            pos += 2;
        }
        const QByteArray payload = body.mid(pos);

        if (qos == 1) {
            QByteArray ack;
            ack.append(char((id >> 8) & 0xFF));
            ack.append(char(id & 0xFF));
            sendPacket(0x40, ack); // PUBACK
        } else if (qos == 2) {
            QByteArray rec;
            rec.append(char((id >> 8) & 0xFF));
            rec.append(char(id & 0xFF));
            m_pendingPublishRel.insert(id);
            m_pendingTopics.insert(id, topic);
            sendPacket(0x50, rec); // PUBREC
            return; // QoS2 消息在收到 PUBREL 后再上抛，避免重复
        }
        emit messageReceived(topic, payload, qos);
        break;
    }
    case 0x4: { // PUBACK
        if (body.size() >= 2) {
            const quint16 id = (quint16(quint8(body.at(0))) << 8) | quint8(body.at(1));
            m_pendingPublishAck.remove(id);
        }
        break;
    }
    case 0x5: { // PUBREC
        if (body.size() >= 2) {
            const quint16 id = (quint16(quint8(body.at(0))) << 8) | quint8(body.at(1));
            if (m_pendingPublishRec.remove(id)) {
                QByteArray rel;
                rel.append(char((id >> 8) & 0xFF));
                rel.append(char(id & 0xFF));
                m_pendingPublishRel.insert(id);
                sendPacket(0x62, rel); // PUBREL
            }
        }
        break;
    }
    case 0x6: { // PUBREL
        if (body.size() < 2) {
            return;
        }
        const quint16 id = (quint16(quint8(body.at(0))) << 8) | quint8(body.at(1));
        QByteArray comp;
        comp.append(char((id >> 8) & 0xFF));
        comp.append(char(id & 0xFF));
        sendPacket(0x70, comp); // PUBCOMP

        if (m_pendingPublishRel.remove(id)) {
            const QString topic = m_pendingTopics.take(id);
            emit messageReceived(topic, QByteArray(), 2);
        }
        break;
    }
    case 0x7: { // PUBCOMP
        if (body.size() >= 2) {
            const quint16 id = (quint16(quint8(body.at(0))) << 8) | quint8(body.at(1));
            m_pendingPublishRel.remove(id);
            m_pendingTopics.remove(id);
        }
        break;
    }
    case 0x9: { // SUBACK
        if (body.size() < 3) {
            return;
        }
        const quint16 id = (quint16(quint8(body.at(0))) << 8) | quint8(body.at(1));
        const QString topic = m_pendingSubscriptions.take(id);
        const quint8 grantedQos = quint8(body.at(2));
        emit topicSubscribed(topic, grantedQos);
        break;
    }
    case 0xB: { // UNSUBACK
        if (body.size() >= 2) {
            const quint16 id = (quint16(quint8(body.at(0))) << 8) | quint8(body.at(1));
            const QString topic = m_pendingSubscriptions.take(id);
            emit topicUnsubscribed(topic);
        }
        break;
    }
    default:
        break;
    }
}