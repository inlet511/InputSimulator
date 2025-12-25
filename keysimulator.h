#ifndef KEYSIMULATOR_H
#define KEYSIMULATOR_H

#include <QWidget>
#include <QPushButton>
#include <QComboBox>
#include <dinput.h>
#include "interception.h"

QT_BEGIN_NAMESPACE
namespace Ui { class KeySimulator; }
QT_END_NAMESPACE

class KeySimulator : public QWidget
{
    Q_OBJECT

public:
    KeySimulator(QWidget *parent = nullptr);
    ~KeySimulator();

    // 核心接口：业务逻辑统一调用这两个
    void simulateKeyDown(int scanCode);
    void simulateKeyUp(int scanCode);
    bool nativeEvent(const QByteArray &eventType, void *message, long *result) override;

private slots:
    // UI 交互槽函数
    void on_inputType_combo_currentIndexChanged(int index);

private:
    Ui::KeySimulator *ui;

    // --- DirectInput 资源 ---
    IDirectInput8* pDI = nullptr;
    IDirectInputDevice8* pKeyboard = nullptr;
    bool initDirectInput(); // 初始化 DI
    void cleanupDirectInput(); // 清理 DI

    // --- Interception 资源 ---
    InterceptionContext context = 0;
    InterceptionDevice device = 0;
    void initInterception(); // 初始化拦截驱动
    void cleanupInterception(); // 清理拦截驱动
    void sendInterceptionStroke(int scanCode, int state);

    // --- Windows API 辅助 ---
    void sendWinAPIScanCode(int scanCode, bool isKeyDown);
};
#endif // KEYSIMULATOR_H
