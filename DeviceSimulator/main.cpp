#include <QCoreApplication>
#include <QUdpSocket>
#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QDateTime>
#include <QDebug>

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    // 设备ID和心跳间隔，可以从命令行传，也可以直接改
    QString deviceId = "dev01";
    int intervalSec = 2;
    if (argc > 1) deviceId = QString(argv[1]);
    if (argc > 2) intervalSec = QString(argv[2]).toInt();

    QUdpSocket sock;
    // 方法二：直接写IP地址字符串
    sock.bind(QHostAddress("127.0.0.1"), 0);
    QHostAddress serverAddr("127.0.0.1");
    quint16 serverPort = 45454;
    int seq = 0;

    // 定时发心跳
    QTimer hbTimer;
    QObject::connect(&hbTimer, &QTimer::timeout, [&]() {
        seq++;
        QJsonObject obj;
        obj["device_id"] = deviceId;
        obj["msg_type"] = "heartbeat";
        obj["timestamp"] = QDateTime::currentMSecsSinceEpoch();
        obj["seq"] = seq;

        QJsonObject payload;
        payload["rssi"] = -50;
        payload["uptime"] = seq * intervalSec;
        obj["payload"] = payload;

        QByteArray data = QJsonDocument(obj).toJson(QJsonDocument::Compact);
        sock.writeDatagram(data, serverAddr, serverPort);
        qDebug() << "[SEND]" << deviceId << data;
    });
    hbTimer.start(intervalSec * 1000);

    // 收命令，回 ACK
    QObject::connect(&sock, &QUdpSocket::readyRead, [&]() {
        while (sock.hasPendingDatagrams()) {
            QByteArray data;
            data.resize(int(sock.pendingDatagramSize()));
            QHostAddress from;
            quint16 fromPort = 0;
            sock.readDatagram(data.data(), data.size(), &from, &fromPort);

            qDebug() << "[RECV]" << data;

            QJsonParseError err;
            QJsonDocument doc = QJsonDocument::fromJson(data, &err);
            if (err.error != QJsonParseError::NoError || !doc.isObject())
                continue;

            QJsonObject cmd = doc.object();
            if (cmd["msg_type"].toString() == "command") {
                QJsonObject ack;
                ack["device_id"] = deviceId;
                ack["msg_type"] = "cmd_ack";
                ack["seq"] = cmd["seq"].toInt();
                ack["status"] = "ok";

                QJsonObject payload;
                payload["firmware"] = "sim-1.0";
                payload["online"] = true;
                ack["payload"] = payload;

                QByteArray ackData = QJsonDocument(ack).toJson(QJsonDocument::Compact);
                sock.writeDatagram(ackData, from, fromPort);
                qDebug() << "[ACK]" << deviceId << ackData;
            }
        }
    });

    qDebug() << "Simulator started:" << deviceId << "interval" << intervalSec << "s";
    return a.exec();
}
