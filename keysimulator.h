#ifndef KEYSIMULATOR_H
#define KEYSIMULATOR_H

#include <QWidget>
#include <QPushButton>
#include <QComboBox>
#include <dinput.h>
#include "interception.h"
#include <QTimer>
#include "inputthread.h"
#include "keymonitorthread.h"

QT_BEGIN_NAMESPACE
namespace Ui { class KeySimulator; }
QT_END_NAMESPACE

// 定义一个结构体来存储按键信息
struct SpecialKeyDef {
    QString name;
    int scanCode;
    bool isExtended; // 是否是扩展键 (方向键通常需要这个标志，否则会被识别为数字键)
};


class KeySimulator : public QWidget
{
    Q_OBJECT

public:
    KeySimulator(QWidget *parent = nullptr);
    ~KeySimulator();

    // 核心接口：业务逻辑统一调用这两个
    void simulateKeyDown(int scanCode);
    void simulateKeyUp(int scanCode);

    InputThread *m_inputThread;

    // 定义按键映射表
    QList<SpecialKeyDef> specialKeys = {
        {"btn_Esc",   0x01, false},
        {"btn_Backspace", 0x0E, false},
        {"btn_Tab",   0x0F, false},
        {"btn_Enter", 0x1C, false},
        {"btn_Ctrl",  0x1D, false}, // 左 Ctrl
        {"btn_Shift", 0x2A, false}, // 左 Shift
        {"btn_Alt",   0x38, false}, // 左 Alt
        {"btn_Space", 0x39, false},


        // 方向键通常是扩展键 (E0)，需要特殊处理
        {"btn_Up",    0x48, true},
        {"btn_Left",  0x4B, true},
        {"btn_Right", 0x4D, true},
        {"btn_Down",  0x50, true}
    };

private slots:



private:
    Ui::KeySimulator *ui;

    // --- Interception 资源 ---
    InterceptionContext context = 0;

    void initInterception(); // 初始化拦截驱动
    void cleanupInterception(); // 清理拦截驱动
    void sendInterceptionStroke(int scanCode, int state);

    void simulate_mouse_move_rel(int dx, int dy);
    void simulate_left_mouse_click();
    void simulate_right_mouse_click();

    // 【新增】专门存放鼠标 ID 的列表
    QVector<InterceptionDevice> m_mouseDeviceIds;
    // 你可能之前已经有了存放键盘 ID 的列表
    QVector<InterceptionDevice> m_keyboardDeviceIds;

    // --- 【新增】鼠标连发相关变量 ---
    QTimer *m_mouseRepeatTimer; // 负责连续移动的定时器
    int m_currentMoveX = 0;     // 当前X轴移动量
    int m_currentMoveY = 0;     // 当前Y轴移动量


    void checkMouseTimer();
    KeyMonitorThread* keymonitor = nullptr;

};
#endif // KEYSIMULATOR_H
