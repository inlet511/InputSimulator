#include "keysimulator.h"
#include "ui_keysimulator.h"
#include <QDebug>
#include <Windows.h>
#include <QTimer>
#include <QScreen>

// 静态辅助函数：字符转扫描码 (Set 1)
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
    // 2. 计算坐标    // x = 屏幕宽度 - 窗口宽度 - 边距
    // y = 屏幕高度 - 窗口高度 - 边距
    int margin = 20;
    // 距离边缘 20 像素，可自行调整
    int x = screenRect.width() - this->width() - margin;
    int y = screenRect.height() - this->height() - margin;
    // 3. 移动窗口
    this->move(x, y);

    // --- 关键修改 1: 窗口置顶，且无边框 (看起来更像辅助工具) ---
    this->setWindowFlags(Qt::WindowStaysOnTopHint | Qt::FramelessWindowHint | Qt::Tool);
    // --- 关键修改 2: 这一步至关重要，防止点击抢走焦点 ---
    // 获取当前原生窗口句柄
    HWND hwnd = (HWND)this->winId();
    // 获取当前扩展样式
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    // 追加 WS_EX_NOACTIVATE (不激活) 和 WS_EX_APPWINDOW
    // WS_EX_NOACTIVATE = 0x08000000L
    SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_NOACTIVATE);

    // 连接切换信号
    connect(ui->inputType_combo, SIGNAL(currentIndexChanged(int)),
            this, SLOT(on_inputType_combo_currentIndexChanged(int)));

    // 2. 绑定按键事件
    // 注意：我们不需要在切换模式时重新 connect，因为 simulateKeyDown 内部会判断当前模式
    for (int i = 0; i < 26; ++i) {
        char keyChar = 'A' + i;
        QString btnName = QString("btn_%1").arg(QChar(keyChar));
        QPushButton *btn = this->findChild<QPushButton *>(btnName);

        if (btn) {
            int scan = keyToScanCode(keyChar);
            // Lambda 捕获 scan code，按键时直接调用统一接口
            connect(btn, &QPushButton::pressed, this, [this, scan]() {
                simulateKeyDown(scan);
            });
            connect(btn, &QPushButton::released, this, [this, scan]() {
                simulateKeyUp(scan);
            });
        }
    }

    // 3. 触发一次默认初始化 (根据当前 ComboBox 选中的项)
    on_inputType_combo_currentIndexChanged(ui->inputType_combo->currentIndex());

    QList<QPushButton *> allButtons = this->findChildren<QPushButton *>();
    for (QPushButton *btn : allButtons) {
        btn->setFocusPolicy(Qt::NoFocus);
    }

    RegisterHotKey((HWND)this->winId(), 100, 0x4000, VK_F9);

    ui->inputType_combo->setFocusPolicy(Qt::NoFocus);

    QList<QComboBox *> allBoxes = this->findChildren<QComboBox *>();
    for (QComboBox *box : allBoxes) {
        box->setFocusPolicy(Qt::NoFocus);
    }
}

KeySimulator::~KeySimulator()
{
    cleanupDirectInput();
    cleanupInterception();
    delete ui;
}

// --- 模式切换核心逻辑 ---
void KeySimulator::on_inputType_combo_currentIndexChanged(int index)
{
    qDebug() << "Switching Input Mode to Index:" << index;

    // 1. 先清理所有旧资源，防止冲突或内存泄漏
    cleanupDirectInput();
    cleanupInterception();

    // 2. 根据新索引初始化新资源
    switch (index) {
    case 0: // Windows API
        // 不需要特殊初始化
        break;
    case 1: // DirectInput
        if (!initDirectInput()) {
            qDebug() << "DirectInput Initialization Failed!";
        } else {
            qDebug() << "DirectInput Initialized.";
        }
        break;
    case 2: // Interception
        initInterception();
        qDebug() << "Interception Initialized.";
        break;
    }
}

// --- 统一按键按下入口 ---
void KeySimulator::simulateKeyDown(int scanCode)
{
    int mode = ui->inputType_combo->currentIndex();

    if (mode == 2) {
        // Interception 模式
        sendInterceptionStroke(scanCode, INTERCEPTION_KEY_DOWN);
    }
    else if (mode == 1) {
        // DirectInput 模式
        // 说明：DirectInput 游戏通常读取扫描码。
        // 虽然我们初始化了 DI 设备(用于读取)，但模拟输入还是要靠 SendInput 发送扫描码。
        sendWinAPIScanCode(scanCode, true);
    }
    else {
        // Windows API 模式 (默认)
        // 这里暂时不做，或者可以写发送 Virtual Key 的逻辑
        qDebug() << "Windows API mode not implemented yet for code:" << scanCode;
    }
}

// --- 统一按键抬起入口 ---
void KeySimulator::simulateKeyUp(int scanCode)
{
    int mode = ui->inputType_combo->currentIndex();

    if (mode == 2) {
        sendInterceptionStroke(scanCode, INTERCEPTION_KEY_UP);
    }
    else if (mode == 1) {
        sendWinAPIScanCode(scanCode, false);
    }
    // Windows API 模式忽略
}

bool KeySimulator::nativeEvent(const QByteArray &eventType, void *message, long *result)
{
    MSG* msg = static_cast<MSG*>(message);
    if (msg->message == WM_HOTKEY) {
        if (msg->wParam == 100) { // ID 100 是我们在上面注册的 F9
            qDebug() << "F9 Pressed - Simulating W via Interception";
            // 执行模拟逻辑
            simulateKeyDown(0x11); // W Down

            QTimer::singleShot(500, this, [this](){
                simulateKeyUp(0x11);
            }); // 0.5秒后 W Up
            return true;
        }
    }
    return QWidget::nativeEvent(eventType, message, result);
}

// --- Interception 实现 ---
void KeySimulator::initInterception()
{
    if (!context) {
        context = interception_create_context();
        device = 1; // 简单设定为1，建议结合之前的循环发送策略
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

    // 群发策略：确保命中键盘设备
    for (int i = 1; i <= 10; ++i) {
        interception_send(context, i, (InterceptionStroke *)&stroke, 1);
    }
}

// --- DirectInput 实现 ---
bool KeySimulator::initDirectInput()
{
    HINSTANCE hInstance = GetModuleHandle(nullptr);
    if (FAILED(DirectInput8Create(hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (void**)&pDI, nullptr))) {
        return false;
    }
    if (FAILED(pDI->CreateDevice(GUID_SysKeyboard, &pKeyboard, nullptr))) {
        pDI->Release(); pDI = nullptr;
        return false;
    }
    if (FAILED(pKeyboard->SetDataFormat(&c_dfDIKeyboard))) {
        cleanupDirectInput();
        return false;
    }
    // 注意：设置协作级别
    if (FAILED(pKeyboard->SetCooperativeLevel((HWND)this->winId(), DISCL_FOREGROUND | DISCL_NONEXCLUSIVE))) {
        cleanupDirectInput();
        return false;
    }
    pKeyboard->Acquire();
    return true;
}

void KeySimulator::cleanupDirectInput()
{
    if (pKeyboard) {
        pKeyboard->Unacquire();
        pKeyboard->Release();
        pKeyboard = nullptr;
    }
    if (pDI) {
        pDI->Release();
        pDI = nullptr;
    }
}

// --- 传统的 SendInput (用于 DirectInput 兼容模式) ---
void KeySimulator::sendWinAPIScanCode(int scanCode, bool isKeyDown)
{
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wScan = (WORD)scanCode;
    // 关键点：设置 KEYEVENTF_SCANCODE 标志，这会让 DirectInput 游戏识别到物理扫描码
    input.ki.dwFlags = KEYEVENTF_SCANCODE;

    if (!isKeyDown) {
        input.ki.dwFlags |= KEYEVENTF_KEYUP;
    }

    SendInput(1, &input, sizeof(INPUT));
}
