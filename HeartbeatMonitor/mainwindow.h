#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QUdpSocket>
#include <QTimer>
#include <QJsonObject>
#include <QTableWidgetItem>
#include <QHash>
#include <QDateTime>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onReadyRead();      // 处理收到的UDP数据
    void checkOffline();     // 定时检查设备是否离线

    void on_pushButton_clicked();

private:
    Ui::MainWindow *ui;
    QUdpSocket *udpSocket;   // 监听网络的Socket
    QTimer *checkTimer;      // 定时器

    QHash<QString, QDateTime> m_lastSeen;       // 记录设备最后心跳时间
    QHash<QString, bool> m_isOnline;

    QHash<QString, QHostAddress> m_devIp;
    QHash<QString, quint16> m_devPort;

    // 设备表相关设置
    void initTable();
    void updateDeviceTable(QString deviceId, bool isOnline);
    void appendLog(QString text);
};
#endif // MAINWINDOW_H
