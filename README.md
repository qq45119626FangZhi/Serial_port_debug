## 项目描述

一个基于 Qt 6 的跨平台串口 / MQTT 调试助手，主要用于开发过程中与下位机（如单片机、嵌入式设备）进行通信调试。程序提供图形界面，以 **Tab 页签**形式集成两大调试模块：

- **串口页**：枚举本机串口、配置波特率、发送文本指令，并以日志形式实时显示接收数据，便于快速验证下位机的通信协议和数据输出。
- **MQTT 页**：连接 MQTT Broker，支持订阅 / 发布消息（QoS 0/1/2），用于与 IoT 平台、云端服务进行消息联调。

  
<img width="998" height="663" alt="image" src="https://github.com/user-attachments/assets/b98b02a3-9c3d-443e-9b48-98f09b5eb29b" />
<img width="995" height="648" alt="image" src="https://github.com/user-attachments/assets/b254f231-3879-4531-b964-017ca079fb3e" />
<img width="1059" height="593" alt="image" src="https://github.com/user-attachments/assets/c04d3647-999f-4ead-9e04-40467d898a84" />




可执行程序包：release/SerialPort.exe

## 技术栈

- **语言 / 标准**：C++
- **框架**：Qt 6.5+（Core、Widgets、SerialPort、Network 模块）
- **构建系统**：CMake 3.19+，使用 `qt_standard_project_setup()` 与 `qt_add_executable()`
- **MQTT 实现**：基于 `QTcpSocket` 手写 MQTT 3.1.1 协议引擎（无第三方依赖）
- **UI 描述**：Qt Designer 的 `.ui` 文件，编译时由 `uic` 自动生成对应 `ui_*.h`

## 项目架构

```
Serial_port_debug/
├── CMakeLists.txt            # 构建配置：查找 Qt6 组件、定义可执行文件、链接库与部署脚本
├── main.cpp                  # 程序入口：创建 QApplication 与 MainWindow，进入事件循环
├── mainwindow.h / mainwindow.cpp   # 主窗口：仅初始化 QTabWidget 页签，不承载业务逻辑
├── serial_port/              # 串口模块（功能独立）
│   ├── serial_port_page.h    # 串口页类声明：槽函数、串口对象、接收缓冲区与定时器
│   ├── serial_port_page.cpp  # 串口页实现：串口初始化、参数配置、收发数据与日志显示
│   └── serial_port_page.ui   # 串口页布局：串口设置区、数据收发区、连接状态与日志显示区
├── mqtt/                     # MQTT 模块（功能独立）
│   ├── mqtt_client.h         # MQTT 3.1.1 协议引擎接口：连接、订阅、发布
│   ├── mqtt_client.cpp       # MQTT 3.1.1 协议实现：报文编解码、QoS 握手、心跳
│   ├── mqtt_page.h           # MQTT 页类声明：页面槽函数与 MQTT 客户端对象
│   ├── mqtt_page.cpp         # MQTT 页实现：连接管理、订阅/发布与日志显示
│   └── mqtt_page.ui          # MQTT 页布局：连接设置、订阅区、发布区与日志显示区
├── build.bat                 # 一键构建 + 精简部署 + 打包自解压单文件
└── README.md                 # 项目说明文档
```

整体为单窗口、事件驱动架构，主窗口只负责页签组织，各功能模块完全独立、互不干扰：

| 模块 | 职责 |
| --- | --- |
| `main.cpp` | 应用启动入口，负责初始化 Qt 应用与主窗口 |
| `MainWindow`（`mainwindow.h/.cpp`） | 仅创建 `QTabWidget` 并添加「串口 / MQTT」两个页签 |
| `SerialPortPage`（`serial_port/serial_port_page.*`） | 串口调试：管理 `QSerialPort` 生命周期、收发数据与日志输出 |
| `MqttClient`（`mqtt/mqtt_client.*`） | MQTT 协议引擎：基于 `QTcpSocket` 实现 MQTT 3.1.1 报文处理 |
| `MqttPage`（`mqtt/mqtt_page.*`） | MQTT 调试：连接 Broker、订阅/发布消息与日志输出 |

## 串口核心实现

- **串口管理**：可配置波特率（默认 115200）、数据位（5/6/7/8）、校验位（None/Even/Odd/Space/Mark）、停止位（1/1.5/2），无流控；串口打开时修改参数即时生效。
- **串口枚举**：通过 `QSerialPortInfo::availablePorts()` 刷新端口列表，显示「串口名 - 描述」，刷新时保留当前选中项。
- **打开/关闭**：「打开串口」按钮在打开与关闭之间切换，关闭时清空接收缓冲区。
- **数据发送**：点击「发送」按钮或在输入框按回车，将 UTF-8 文本写入串口并立即 `flush()`，按当前 TX 过滤与显示模式记录日志。
- **RX/TX 过滤**：`RX` 勾选时只显示接收数据，`TX` 勾选时只显示发送数据，两者都勾选则都显示（默认都勾选）。
- **HEX 显示**：勾选 `HEX` 时日志中的数据以十六进制字节显示（如 `48 65 6C 6C 6F`），否则显示文本（默认不勾选）；切换 HEX 或 RX/TX 过滤时会即时重绘已有日志。
- **数据接收**：`readyRead` 信号触发读取，数据先进入 `m_rxBuffer` 缓冲区：
  - 按 `\n` 拆分为行并去掉行尾 `\r`，逐行显示；
  - 对无换行结尾的残片，使用 50ms 单次 `QTimer` 延迟刷新后输出，避免粘包丢失；
  - 文本模式下解码优先按 UTF-8，若出现替换字符则回退到本地编码（`fromLocal8Bit`）。
- **日志展示**：`QTextBrowser` 输出带 `HH:mm:ss` 时间戳的日志，最大保留 2000 行，支持一键清空。
- **错误处理**：监听 `errorOccurred` 信号，将串口错误信息写入日志。

## MQTT 核心实现

- **协议引擎**（`MqttClient`）：独立实现 MQTT 3.1.1 协议，基于 `QTcpSocket`，无需任何第三方库：
  - 报文编解码：可变头 + 剩余长度（变长编码）、分包 / 粘包处理；
  - 完整支持 **CONNECT / CONNACK / SUBSCRIBE / SUBACK / UNSUBSCRIBE / UNSUBACK / PUBLISH / DISCONNECT / PINGREQ / PINGRESP**；
  - **QoS 0/1/2 全兼容**：QoS1 的 PUBACK 确认、QoS2 的 PUBREC→PUBREL→PUBCOMP 四次握手与消息去重；
  - **心跳保活**：按 CONNECT 的 KeepAlive 周期自动发送 PINGREQ，可自动感知对端存活。
- **连接设置**：服务器地址、端口（默认 1883）、客户端 ID、用户名 / 密码（可选），支持 Clean Session；
- **订阅管理**：输入主题（支持通配符 `#`、`+`）与 QoS 选择，一键订阅 / 取消订阅，通过 SUBACK 反馈实际授权 QoS；
- **消息发布**：主题 + 内容 + QoS 选择，点击发布或按回车快捷发送，支持 UTF-8 / 文本和十六进制显示；
- **日志展示**：与串口页一致的带时间戳日志系统（最大 2000 行），每条记录显示收发方向与主题，支持 RX/TX 过滤、HEX 显示与一键清空；
- **状态反馈**：连接状态、断线 / 认证失败等错误信息实时输出到日志区。

## 功能特性

- 顶部 Tab 页签切换，串口与 MQTT 功能完全独立、互不影响
- **串口**：刷新 / 选择串口，可配置波特率、数据位、校验位、停止位
- **串口**：文本发送（回车或按钮触发），RX / TX 独立过滤显示，HEX 十六进制显示模式
- **串口**：实时接收与按行解析显示，自动兼容 UTF-8 与本地编码
- **MQTT**：连接 / 断开 Broker，可配置账号认证，自动心跳保活
- **MQTT**：主题订阅 / 取消订阅（支持通配符），消息发布，QoS 0/1/2 完整协议支持
- 收发日志带时间戳，支持 RX / TX 过滤、HEX 显示与一键清空
- 连接状态实时显示（未连接 / 已连接）

## 构建与打包

直接双击项目根目录的 `build.bat`，脚本会一次性完成：

1. 初始化 MSVC 2022 x64 环境
2. CMake 配置 + Ninja 编译 Release 版本
3. 精简部署（仅保留必要的 Qt 运行库、平台插件和 VC 运行库 DLL）
4. 用 WinRAR 打包成单文件自解压程序 `SerialPort.exe`（约 10 MB）

生成的可执行文件位于 `release/` 文件夹，点击 `SerialPort.exe` 即可运行（自解压到临时目录，退出自动清理）。构建中间产物在 `build/` 目录下。

> 构建脚本中的工具链路径（Qt 6.12.0、VS 2022、CMake、Ninja、WinRAR）需与本机环境一致，如路径不同请修改 `build.bat` 开头的变量。
> MQTT 页仅供联调使用，实际接入产线请为 Broker 配置 TLS 与访问控制等安全措施。

