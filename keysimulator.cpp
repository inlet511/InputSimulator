#include "keysimulator.h"
#include "ui_keysimulator.h"
#include <QDebug>
#include <Windows.h>
#include <QTimer>
#include <QScreen>
#include <QThread>
#include <QKeyEvent>


static int keyToScanCode(char key)
{
    switch (key) {
    case 'A': return 0x1E; case 'B': return 0x30; case 'C': return 0x2E; case 'D': return 0x20;
    case 'E': return 0x12; case 'F': return 0x21; case 'G': return 0x22; case 'H': return 0x23;
    case 'I': return 0x17; case 'J': return 0x24; case 'K': return 0x25; case 'L': return 0x26;
    case 'M': return 0x32; case 'N': return 0x31; case 'O': return 0x18; case 'P': return 0x19;
    case 'Q': return 0x10; case 'R': return 0x13; case 'S': return 0x1F; case 'T': return 0x14;
    case 'U': return 0x16; case 'V': return 0x2F; case 'W': return 0x11; case 'X': return 0x2D;
    case 'Y': return 0x15; case 'Z': return 0x2C;
    default: return 0;
    }
}

KeySimulator::KeySimulator(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::KeySimulator)
{
    ui->setupUi(this);

    QScreen *screen = QGuiApplication::primaryScreen();
    QRect screenRect = screen->availableGeometry();
    int margin = 20;
    int x = screenRect.width() - this->width() - margin;
    int y = screenRect.height() - this->height() - margin;
    this->move(x, y);

    // --- 1: 窗口置顶，且无边框 (看起来更像辅助工具) ---
    this->setWindowFlags(Qt::WindowStaysOnTopHint | Qt::FramelessWindowHint | Qt::Tool);

    HWND hwnd = (HWND)this->winId();
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_NOACTIVATE);

    initInterception();

    m_inputThread = new InputThread(this);
    m_inputThread->start();

    m_mouseRepeatTimer = new QTimer(this);
    m_mouseRepeatTimer->setInterval(10);


    connect(m_mouseRepeatTimer, &QTimer::timeout, this, [this]() {
        // 从线程读取状态
        int dx = m_inputThread->moveX;
        int dy = m_inputThread->moveY;

        // 1. 处理移动
        if (dx != 0 || dy != 0) {
            // 可以在这里乘一个倍率 speed
            int speed = 4;
            simulate_mouse_move_rel(dx * speed, dy * speed);
        }

        // 2. 处理点击 (读取原子变量后立即重置，防止连续点击)
        if (m_inputThread->isLeftClick.fetchAndStoreOrdered(0)) {
            simulate_left_mouse_click();
        }
        if (m_inputThread->isRightClick.fetchAndStoreOrdered(0)) {
            simulate_right_mouse_click();
        }
    });

    m_mouseRepeatTimer->start(); // 始终运行，因为它消耗极低，只在有输入时才发指令

    // 2. 绑定按键事件
    for (int i = 0; i < 26; ++i) {
        char keyChar = 'A' + i;
        QString btnName = QString("btn_%1").arg(QChar(keyChar));
        QPushButton *btn = this->findChild<QPushButton *>(btnName);

        if (btn) {
            int scan = keyToScanCode(keyChar);
            connect(btn, &QPushButton::pressed, this, [this, scan]() {
                simulateKeyDown(scan);
            });
            connect(btn, &QPushButton::released, this, [this, scan]() {
                simulateKeyUp(scan);
            });
        }
    }


    QList<QPushButton *> allButtons = this->findChildren<QPushButton *>();
    for (QPushButton *btn : allButtons) {
        btn->setFocusPolicy(Qt::NoFocus);
    }


    // ==========================================
    // 新增：特殊按键绑定 (Esc, Ctrl, Arrows 等)
    // ==========================================
    // 遍历并绑定信号
    for (const auto &keyDef : specialKeys) {
        QPushButton *btn = this->findChild<QPushButton *>(keyDef.name);
        if (btn) {
            // 绑定按下事件
            connect(btn, &QPushButton::pressed, this, [this, keyDef]() {
                int state = INTERCEPTION_KEY_DOWN;
                if (keyDef.isExtended) {
                    state |= INTERCEPTION_KEY_E0; // 加上 E0 标志 (0x02)
                }
                sendInterceptionStroke(keyDef.scanCode, state);
            });

            // 绑定松开事件
            connect(btn, &QPushButton::released, this, [this, keyDef]() {
                int state = INTERCEPTION_KEY_UP;
                if (keyDef.isExtended) {
                    state |= INTERCEPTION_KEY_E0; // 加上 E0 标志
                }
                sendInterceptionStroke(keyDef.scanCode, state);
            });

            // 设置不获取焦点，防止点击按钮后键盘焦点停留在按钮上
            btn->setFocusPolicy(Qt::NoFocus);
        } else {
            qDebug() << "Warning: Button not found:" << keyDef.name;
        }
    }

    this->setFocusPolicy(Qt::StrongFocus);
    this->setFocus();

    keymonitor = new KeyMonitorThread();
    keymonitor->start();
}

KeySimulator::~KeySimulator()
{
    // 退出时清理线程
    if (m_inputThread) {
        m_inputThread->stop();
        m_inputThread->wait(); // 等待线程安全结束，防止崩溃
        delete m_inputThread;
    }

    delete keymonitor;

    cleanupInterception();
    delete ui;
}


void KeySimulator::simulateKeyDown(int scanCode)
{
    sendInterceptionStroke(scanCode, INTERCEPTION_KEY_DOWN);
}

void KeySimulator::simulateKeyUp(int scanCode)
{
    sendInterceptionStroke(scanCode, INTERCEPTION_KEY_UP);
}

// --- Interception 实现 ---
void KeySimulator::initInterception()
{
    if (!context) {
        context = interception_create_context();
    }
    // 2. 清空旧数据
    m_mouseDeviceIds.clear();
    // 3. 遍历所有可能的设备 ID (INTERCEPTION_MAX_DEVICE 通常是 20)
    for (int i = 1; i < INTERCEPTION_MAX_DEVICE; ++i)
    {
        if (interception_is_mouse(i))
        {
            m_mouseDeviceIds.append(i);
        }
        else if (interception_is_keyboard(i)) {
            m_keyboardDeviceIds.append(i);
        }
    }
}

void KeySimulator::cleanupInterception()
{
    if (context) {
        interception_destroy_context(context);
        context = 0;
    }
}

void KeySimulator::sendInterceptionStroke(int scanCode, int state)
{
    if (!context) return;

    InterceptionKeyStroke stroke;
    stroke.code = scanCode;
    stroke.state = (unsigned short)state;
    stroke.information = 0;

    interception_send(context, m_keyboardDeviceIds[0], (InterceptionStroke *)&stroke, 1);
}

void KeySimulator::simulate_mouse_move_rel(int dx, int dy)
{
    InterceptionMouseStroke mstroke;
    memset(&mstroke, 0, sizeof(mstroke));
    // INTERCEPTION_MOUSE_MOVE_RELATIVE 通常是 0x000
    // 也就是默认就是相对移动
    mstroke.flags = INTERCEPTION_MOUSE_MOVE_RELATIVE;
    mstroke.x = dx; // 正数向右，负数向左
    mstroke.y = dy; // 正数向下，负数向上

    interception_send(context, m_mouseDeviceIds[0], (InterceptionStroke *)&mstroke, 1);
}

void KeySimulator::simulate_left_mouse_click()
{
    InterceptionMouseStroke mstroke;
    memset(&mstroke, 0, sizeof(mstroke));
    // 1. 按下左键
    mstroke.state = INTERCEPTION_MOUSE_LEFT_BUTTON_DOWN;


    interception_send(context, m_mouseDeviceIds[0], (InterceptionStroke *)&mstroke, 1);


    QThread::msleep(10);
    // 2. 抬起左键
    mstroke.state = INTERCEPTION_MOUSE_LEFT_BUTTON_UP;



    interception_send(context, m_mouseDeviceIds[0], (InterceptionStroke *)&mstroke, 1);

}

void KeySimulator::simulate_right_mouse_click()
{
    InterceptionMouseStroke mstroke;
    memset(&mstroke, 0, sizeof(mstroke));
    // 1. 按下左键
    mstroke.state = INTERCEPTION_MOUSE_RIGHT_BUTTON_DOWN;


    interception_send(context, m_mouseDeviceIds[0], (InterceptionStroke *)&mstroke, 1);


    QThread::msleep(10);
    // 2. 抬起左键
    mstroke.state = INTERCEPTION_MOUSE_RIGHT_BUTTON_UP;



    interception_send(context, m_mouseDeviceIds[0], (InterceptionStroke *)&mstroke, 1);

}


