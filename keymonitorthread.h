// 头部引用
#include <QThread>
#include <QDebug>
#include "interception.h"

class KeyMonitorThread : public QThread
{
public:
    InterceptionContext context;
    InterceptionDevice device;

    void run() override {
        // 1. 创建上下文
        context = interception_create_context();

        // 2. 【关键步骤】设置过滤器，告诉驱动我们要监听所有按键
        // 如果漏了这句，receive 永远收不到数据
        interception_set_filter(context, interception_is_keyboard, INTERCEPTION_FILTER_KEY_ALL);

        qDebug() << "--- 键盘监听服务已启动 ---";

        InterceptionStroke stroke;
        // 3. 进入死循环读取硬件信号
        while (interception_receive(context, device = interception_wait(context), &stroke, 1) > 0)
        {
            if (interception_is_keyboard(device))
            {
                InterceptionKeyStroke &k = *(InterceptionKeyStroke *)&stroke;

                // 这里打印的就是真实的物理按键信息！
                qDebug() << "物理按键 -> ScanCode:" << hex << k.code
                         << "State:" << k.state
                         << (k.state >= 2 ? "(Extended)" : "");
            }

            // 4. 【重要】必须把按键发回系统，否则你的键盘会“死”掉（按了没反应）
            interception_send(context, device, &stroke, 1);
        }

        interception_destroy_context(context);
    }
};
