#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QUdpSocket>
#include <QTimer>
#include <QJsonObject>
#include <QTableWidgetItem>


// 👇 数据库相关头文件 👇
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QHostAddress>
#include <QSqlQueryModel>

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
    void onReadyRead();
    void checkOffline();
    void on_pushButton_clicked();
    void on_tabWidget_currentChanged(int index); // 切页签时刷新历史

    void on_pushButton_2_clicked();

    void on_pushButton_3_clicked();

private:
    Ui::MainWindow *ui;
    QUdpSocket *udpSocket;
    QTimer *checkTimer;
    QSqlQueryModel *historyModel;

    QHash<QString, QDateTime> m_lastSeen;
    QHash<QString, bool> m_isOnline;
    QHash<QString, QHostAddress> m_devIp;
    QHash<QString, quint16> m_devPort;

    // 👇 新增数据库对象和函数 👇
    QSqlDatabase db;
    void initDatabase();
    void addEventToDb(QString deviceId, QString eventType, QString detail);
    void loadHistory();

    void initTable();
    void updateDeviceTable(QString deviceId, bool isOnline);
    void appendLog(QString text);
};

#endif // MAINWINDOW_H
