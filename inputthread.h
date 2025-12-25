#ifndef INPUTTHREAD_H
#define INPUTTHREAD_H

#include <QThread>
#include <QAtomicInt>
#include <QDebug>
#include "interception.h" // 引用你的 interception 头文件

class InputThread : public QThread
{
    Q_OBJECT
public:
    explicit InputThread(QObject *parent = nullptr);
    ~InputThread();

    // 这一步很重要：我们需要告诉线程，哪些变量代表鼠标速度
    // 使用原子变量保证线程安全
    QAtomicInt moveX; // -1, 0, 1
    QAtomicInt moveY; // -1, 0, 1
    QAtomicInt isLeftClick;
    QAtomicInt isRightClick;

    void stop();

protected:
    void run() override;

private:
    bool m_running;
    InterceptionContext context;
    InterceptionDevice device;
    InterceptionKeyStroke stroke;
};

#endif // INPUTTHREAD_H
