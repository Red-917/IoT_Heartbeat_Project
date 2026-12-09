\# 物联网设备在线状态与心跳监控系统



\## 1. 项目简介

本项目是基于 Qt C++ 开发的物联网设备监控桌面应用，配合 C++ 编写的 UDP 设备模拟器，实现了设备接入、心跳检测、命令下发与应答、超时离线告警以及 SQLite 数据持久化功能。



\## 2. 目录结构

\- `DeviceSimulator/`：Qt Console 控制台程序，模拟物联网设备周期性发送 UDP 心跳，并响应控制命令。

\- `HeartbeatMonitor/`：Qt Widgets 桌面主程序，负责 UI 展示、网络通信解析和数据库存储。



\## 3. 通信协议 (UDP JSON)

\- \*\*主程序监听端口\*\*：`45454`

\- \*\*心跳消息\*\*：包含 `device\_id`, `msg\_type: heartbeat`, `seq` 等。

\- \*\*命令消息\*\*：包含 `device\_id`, `msg\_type: command`, `command: get\_status`。

\- \*\*应答消息\*\*：包含 `device\_id`, `msg\_type: cmd\_ack`, `status: ok`。



\## 4. 如何运行

1\. 使用 Qt Creator 打开 `HeartbeatMonitor.pro` 并运行主程序。

2\. 使用 Qt Creator 打开 `DeviceSimulator.pro`，并在命令行参数中（或在代码中修改默认值）启动模拟器。

3\. 在主程序界面的“设备总览”中查看在线状态，在“通信日志”查看报文，在“历史记录”查看持久化数据。



\## 5. 核心功能

\- \[x] 多设备心跳接收与在线状态刷新

\- \[x] 超过 6 秒无心跳自动离线变红告警

\- \[x] 控制命令下发与设备 ACK 应答

\- \[x] 基于 SQLite 的事件历史记录持久化

