#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class SerialPortPage;
class MqttPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    SerialPortPage *m_serialPage;
    MqttPage *m_mqttPage;
};
#endif // MAINWINDOW_H