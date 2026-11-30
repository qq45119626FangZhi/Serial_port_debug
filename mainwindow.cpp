#include "mainwindow.h"

#include "mqtt/mqtt_page.h"
#include "serial_port/serial_port_page.h"

#include <QTabWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_serialPage(new SerialPortPage(this))
    , m_mqttPage(new MqttPage(this))
{
    auto *tabWidget = new QTabWidget(this);
    tabWidget->addTab(m_serialPage, QStringLiteral("串口"));
    tabWidget->addTab(m_mqttPage, QStringLiteral("MQTT"));
    setCentralWidget(tabWidget);

    setWindowTitle(QStringLiteral("串口 / MQTT 调试助手"));
}

MainWindow::~MainWindow()
{
    delete m_serialPage;
    delete m_mqttPage;
}