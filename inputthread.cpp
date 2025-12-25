#include "inputthread.h"

// 小键盘扫描码定义 (你可以根据之前的测试微调)
#define SC_NUM_4 75
#define SC_NUM_6 77
#define SC_NUM_8 72
#define SC_NUM_5 76
#define SC_NUM_7 71
#define SC_NUM_9 73

InputThread::InputThread(QObject *parent) : QThread(parent)
{
    m_running = true;
    moveX = 0;
    moveY = 0;
    isLeftClick = 0;
    isRightClick = 0;
}

InputThread::~InputThread()
{
    stop();
    wait();
}

void InputThread::stop()
{
    m_running = false;
    // 这里其实有个小问题：interception_wait 是阻塞的
    // 真正优雅的退出需要发送一个假的信号唤醒它，但为了演示简单，
    // 我们在这个析构里销毁 context 即可
    if(context) interception_destroy_context(context);
}

void InputThread::run()
{
    context = interception_create_context();

    // 【关键】：设置过滤器，只监听键盘按下和弹起
    interception_set_filter(context, interception_is_keyboard, INTERCEPTION_FILTER_KEY_ALL);

    while (m_running && context) {
        // 1. 阻塞等待下一个键盘信号 (相当于在这里设卡)
        // 这个函数会拦截系统所有的键盘输入，如果不 forward，按键就无效了
        device = interception_wait(context);

        if (interception_is_keyboard(device)) {
            InterceptionKeyStroke &kstroke = *(InterceptionKeyStroke *) &stroke; // 获取按键数据

            // 读取按键信息到结构体
            if (interception_receive(context, device, (InterceptionStroke *)&kstroke, 1) > 0) {

                unsigned short state = kstroke.state;
                int code = kstroke.code;

                // 是否是扩展按键
                bool isExtended = (state & INTERCEPTION_KEY_E0);

                bool isUp = (state & INTERCEPTION_KEY_UP);
                bool isDown = !isUp;
                bool handled = false;

                // --- 逻辑判断区 ---

                // 排除上下左右四个箭头按键
                // 方向键是Extended按键
                if (!isExtended)
                {
                    // 向左 (4)
                    if (code == SC_NUM_4) {
                        moveX = isDown ? -1 : 0;
                        handled = true; // 吃掉这个键
                    }
                    // 向右 (6)
                    else if (code == SC_NUM_6) {
                        moveX = isDown ? 1 : 0;
                        handled = true;
                    }
                    // 向上 (8)
                    else if (code == SC_NUM_8) {
                        moveY = isDown ? -1 : 0;
                        handled = true;
                    }
                    // 向下 (5)
                    else if (code == SC_NUM_5) {
                        moveY = isDown ? 1 : 0;
                        handled = true;
                    }
                    // 左键点击 (7)
                    else if (code == SC_NUM_7) {
                        if (isDown) isLeftClick = 1; // 触发点击信号
                        handled = true;
                    }
                    // 右键点击 (9)
                    else if (code == SC_NUM_9) {
                        if (isDown) isRightClick = 1;
                        handled = true;
                    }
                }

                // --- 决策区 ---
                if (!handled) {
                    // 如果不是我们控制的键（比如 WASD，或者空格），必须放行！
                    // 否则你的键盘就废了
                    interception_send(context, device, (InterceptionStroke *)&kstroke, 1);
                }
            }
        }
    }
}
