#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QJsonDocument>
#include <QJsonParseError>
#include <QHostAddress>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QFileDialog>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
      , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // 1. 初始化 Socket
    udpSocket = new QUdpSocket(this);
    bool ok = udpSocket->bind(QHostAddress("127.0.0.1"), 45454); // 监听45454端口
    if (ok) {
        appendLog("✅ 成功监听 45454 端口，等待设备心跳...");
    } else {
        appendLog("❌ 端口绑定失败，可能被占用！");
    }
    // 接收消息的信号槽连接
    connect(udpSocket, &QUdpSocket::readyRead, this, &MainWindow::onReadyRead);

    // 2. 初始化表格
    initTable();

    // 3. 启动定时器（每秒检查一次离线，目前留空）
    checkTimer = new QTimer(this);
    connect(checkTimer, &QTimer::timeout, this, &MainWindow::checkOffline);
    checkTimer->start(1000);
    initDatabase(); // 初始化数据库
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::initTable()
{
    // 设置表头
    ui->tableWidget->setColumnCount(3);
    ui->tableWidget->setHorizontalHeaderLabels(QStringList() << "设备ID" << "在线状态" << "最后心跳时间");
    ui->tableWidget->horizontalHeader()->setStretchLastSection(true); // 最后一列填满
}

void MainWindow::onReadyRead()
{
    // 接收所有等待的数据包
    while (udpSocket->hasPendingDatagrams()) {
        QByteArray data;
        data.resize(udpSocket->pendingDatagramSize());
        QHostAddress sender;
        quint16 senderPort;
        udpSocket->readDatagram(data.data(), data.size(), &sender, &senderPort);

        // 解析 JSON
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(data, &err);
        if (err.error != QJsonParseError::NoError) {
            appendLog("⚠️ 收到非法 JSON 数据");
            return;
        }

        QJsonObject obj = doc.object();
        QString deviceId = obj["device_id"].toString();
        QString msgType = obj["msg_type"].toString();
        if (msgType == "heartbeat") {
            bool wasOnline = m_isOnline.value(deviceId, false);

            m_lastSeen[deviceId] = QDateTime::currentDateTime();
            m_isOnline[deviceId] = true;
            m_devIp[deviceId] = sender;
            m_devPort[deviceId] = senderPort;

            // 👇 不管怎样，每次都更新界面（刷新最后心跳时间）👇
            updateDeviceTable(deviceId, true);

            // 👇 只有首次上线才写日志和数据库 👇
            if (!wasOnline) {
                appendLog("📥 设备首次上线: " + deviceId);
                addEventToDb(deviceId, "上线", "心跳正常");
            }
        }
        else if (msgType == "cmd_ack") {
            appendLog("📬 收到 " + deviceId + " 的命令回复! 状态: " + obj["status"].toString());
            addEventToDb(deviceId, "指令应答", "收到 ACK");
        }
    }
}

void MainWindow::updateDeviceTable(QString deviceId, bool isOnline)
{
    // 查找表格里是否已经有这个设备了
    QList<QTableWidgetItem*> items = ui->tableWidget->findItems(deviceId, Qt::MatchExactly);

    QString statusStr = isOnline ? "在线" : "离线";
    QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss");

    if (items.isEmpty()) {
        // 新设备，加一行
        int row = ui->tableWidget->rowCount();
        ui->tableWidget->insertRow(row);
        ui->tableWidget->setItem(row, 0, new QTableWidgetItem(deviceId));
        ui->tableWidget->setItem(row, 1, new QTableWidgetItem(statusStr));
        ui->tableWidget->setItem(row, 2, new QTableWidgetItem(timeStr));
    } else {
        // 已有设备，更新状态
        int row = items.first()->row();
        ui->tableWidget->item(row, 1)->setText(statusStr);
        ui->tableWidget->item(row, 2)->setText(timeStr);

        // 如果是离线，把文字变红
        QColor color = isOnline ? Qt::black : Qt::red;
        ui->tableWidget->item(row, 1)->setForeground(QBrush(color));
    }
}

void MainWindow::checkOffline()
{
    QDateTime now = QDateTime::currentDateTime();

    // 遍历所有记录过的设备
    for (auto it = m_lastSeen.begin(); it != m_lastSeen.end(); ++it) {
        QString devId = it.key();
        QDateTime lastTime = it.value();

        // 如果这个设备记录的是“在线”，并且距离上一次心跳超过 6 秒
        if (m_isOnline[devId] == true && lastTime.secsTo(now) > 6) {
            m_isOnline[devId] = false;          // 标记为离线
            updateDeviceTable(devId, false);    // 更新表格为离线（会变红）
            appendLog("❌ 设备离线: " + devId + " (超时)");
            addEventToDb(devId, "离线", "超时未收到心跳");
        }
    }
}
void MainWindow::appendLog(QString text)
{
    QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    ui->textEdit->append("[" + timeStr + "] " + text);
}

void MainWindow::on_pushButton_clicked()
{
    // 1. 看看有没有选中设备
    int row = ui->tableWidget->currentRow();
    if (row < 0) {
        appendLog("⚠️ 请先在表格中点击选中一个设备！");
        return;
    }

    QString devId = ui->tableWidget->item(row, 0)->text();

    // 2. 组装命令的 JSON (发一个要求获取状态的命令)
    QJsonObject cmd;
    cmd["device_id"] = devId;
    cmd["msg_type"] = "command";
    cmd["command"] = "get_status";
    cmd["seq"] = 1001; // 这里我们先简单写死序号

    // 3. 转成字节数组并通过 UDP 发出去
    QByteArray data = QJsonDocument(cmd).toJson(QJsonDocument::Compact);
    udpSocket->writeDatagram(data, m_devIp[devId], m_devPort[devId]);
    // 4. 记录一下日志
    appendLog("📤 发送命令给 " + devId + ": " + QString(data));
    addEventToDb(devId, "指令下发", "get_status");
}
void MainWindow::initDatabase()
{
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName("data.db"); // 数据库文件叫 data.db

    if (db.open()) {
        QSqlQuery query;
        // 建表
        query.exec("CREATE TABLE IF NOT EXISTS events ("
                   "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                   "time VARCHAR(20), "
                   "device_id VARCHAR(50), "
                   "event_type VARCHAR(20), "
                   "detail VARCHAR(200))");
        appendLog("✅ 数据库加载成功");
    } else {
        appendLog("❌ 数据库打开失败");
    }
}

void MainWindow::addEventToDb(QString deviceId, QString eventType, QString detail)
{
    QSqlQuery query;
    query.prepare("INSERT INTO events (time, device_id, event_type, detail) VALUES (?, ?, ?, ?)");
    query.addBindValue(QDateTime::currentDateTime().toString("hh:mm:ss"));
    query.addBindValue(deviceId);
    query.addBindValue(eventType);
    query.addBindValue(detail);
    query.exec();
}

void MainWindow::loadHistory()
{
    ui->tableWidget_history->setColumnCount(4);
    ui->tableWidget_history->setHorizontalHeaderLabels(QStringList() << "时间" << "设备ID" << "事件类型" << "详情");
    ui->tableWidget_history->horizontalHeader()->setStretchLastSection(true);
    ui->tableWidget_history->setRowCount(0); // 清空旧界面数据

    QSqlQuery query("SELECT time, device_id, event_type, detail FROM events ORDER BY id DESC LIMIT 100");
    int row = 0;
    while (query.next()) {
        ui->tableWidget_history->insertRow(row);
        ui->tableWidget_history->setItem(row, 0, new QTableWidgetItem(query.value(0).toString()));
        ui->tableWidget_history->setItem(row, 1, new QTableWidgetItem(query.value(1).toString()));
        ui->tableWidget_history->setItem(row, 2, new QTableWidgetItem(query.value(2).toString()));
        ui->tableWidget_history->setItem(row, 3, new QTableWidgetItem(query.value(3).toString()));
        row++;
    }
}

// 切换 Tab 时触发
void MainWindow::on_tabWidget_currentChanged(int index)
{
    if (index == 2) { // 0是总览，1是日志，2是历史记录
        loadHistory();
    }
}

void MainWindow::on_pushButton_2_clicked()
{
    QSqlQuery query;
    query.exec("DELETE FROM events"); // 清空数据库里的记录
    loadHistory(); // 刷新一下表格界面
    appendLog("🧹 已清空所有历史记录");
}


void MainWindow::on_pushButton_3_clicked()
{
    QString fileName = QFileDialog::getSaveFileName(this, "保存CSV文件", "HistoryData.csv", "CSV Files (*.csv)");
    if (fileName.isEmpty()) return;

    QFile file(fileName);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write("\xEF\xBB\xBF");
        QTextStream out(&file);
        out.setCodec("UTF-8");
        // 写表头
        // 写表头（加上 QString 强转）
        out << QString("时间,设备ID,事件类型,详情\n");
        QSqlQuery query("SELECT time, device_id, event_type, detail FROM events ORDER BY id DESC");
        while (query.next()) {
            out << query.value(0).toString() << ","
                << query.value(1).toString() << ","
                << query.value(2).toString() << ","
                << query.value(3).toString() << "\n";
        }
        file.close();
        appendLog("📁 历史记录已成功导出至: " + fileName);
    }
}

