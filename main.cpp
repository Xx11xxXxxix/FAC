#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include "resource.h"
#include <tchar.h> 

// 链接必要的库
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "kernel32.lib")

// 强制设置为窗口子系统
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")

// 调试模式开关
#ifdef _DEBUG
#define DEBUG_PRINT(fmt, ...) printf(fmt, __VA_ARGS__)
#else
#define DEBUG_PRINT(fmt, ...) // 发布版本中不输出
#endif

#define TARGET_PROCESS_NAME TEXT("FortniteClient-Win64-Shipping.exe")

// 全局变量
HWND g_hMainWnd = NULL;
BOOL g_isClicking = FALSE;
HANDLE g_hClickThread = NULL;
DWORD g_targetPID = 0;
HWND g_targetWindow = NULL;  // 添加目标窗口句柄
WORD g_actionKey = 0;  // 改为单个按键
WORD g_actionModifiers = 0; 
// 函数原型
DWORD WINAPI ClickerThread(LPVOID lpParam);
DWORD FindProcessIdByName(const TCHAR* processName);
HWND FindWindowByProcessId(DWORD processId);  // 新增：通过PID找窗口
void SimulateKeyPress(HWND targetWnd, WORD vkCode);  // 修改参数
WORD StringToVirtualKey(const TCHAR* keyName); // 新函数，处理字符串
INT_PTR CALLBACK MainDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

// 程序入口
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // 隐藏控制台窗口
    HWND hConsole = GetConsoleWindow();
    if (hConsole) {
        ShowWindow(hConsole, SW_HIDE);
    }

    // 初始化通用控件
    InitCommonControls();

    DialogBox(hInstance, MAKEINTRESOURCE(IDD_MAIN_DIALOG), NULL, MainDlgProc);
    return 0;
}

// 对话框消息处理函数
INT_PTR CALLBACK MainDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_INITDIALOG: {
        g_hMainWnd = hwnd;
        g_targetPID = FindProcessIdByName(TARGET_PROCESS_NAME);
        TCHAR buffer[100];
        if (g_targetPID) {
            SetDlgItemText(hwnd, IDC_STATIC_PROCESS_INFO, TARGET_PROCESS_NAME);
            swprintf_s(buffer, 100, TEXT("%lu"), g_targetPID);
            SetDlgItemText(hwnd, IDC_STATIC_PID_INFO, buffer);
        }
        // 设置默认按键为 'A'
        SetDlgItemText(hwnd, IDC_EDIT_ACTION_KEY, TEXT("A"));
        return (INT_PTR)TRUE;
    }

    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
        case IDC_BTN_TOGGLE_CLICK: {
            if (g_isClicking) {
                g_isClicking = FALSE;
                WaitForSingleObject(g_hClickThread, INFINITE);
                CloseHandle(g_hClickThread);
                g_hClickThread = NULL;
                SetDlgItemText(hwnd, IDC_BTN_TOGGLE_CLICK, TEXT("开始连点"));
            }
            else {
                if (g_targetPID == 0) {
                    MessageBox(hwnd, TEXT("未找到Fortnite进程，请先启动游戏并刷新！"), TEXT("错误"), MB_OK);
                    return (INT_PTR)TRUE;
                }

                // 获取输入框中的按键字符
                TCHAR keyName[32]; // 缓冲区足够长，可以容纳 "PageDown" 等长名字
                GetDlgItemText(hwnd, IDC_EDIT_ACTION_KEY, keyName, 32);

                if (keyName[0] == 0) {
                    MessageBox(hwnd, TEXT("请先输入要连点的按键！"), TEXT("错误"), MB_OK);
                    return (INT_PTR)TRUE;
                }

                g_actionKey = StringToVirtualKey(keyName); // 调用我们的新函数
                if (g_actionKey == 0) {
                    MessageBox(hwnd, TEXT("无效的按键，请输入字母或数字！"), TEXT("错误"), MB_OK);
                    return (INT_PTR)TRUE;
                }

                // 找到目标窗口
                g_targetWindow = FindWindowByProcessId(g_targetPID);
                if (g_targetWindow == NULL) {
                    MessageBox(hwnd, TEXT("无法找到游戏窗口！"), TEXT("错误"), MB_OK);
                    return (INT_PTR)TRUE;
                }

                g_isClicking = TRUE;
                g_hClickThread = CreateThread(NULL, 0, ClickerThread, NULL, 0, NULL);
                SetDlgItemText(hwnd, IDC_BTN_TOGGLE_CLICK, TEXT("停止连点"));
            }
            return (INT_PTR)TRUE;
        }
        case IDC_BTN_REFRESH: {
            g_targetPID = FindProcessIdByName(TARGET_PROCESS_NAME);
            TCHAR buffer[100];
            if (g_targetPID) {
                SetDlgItemText(hwnd, IDC_STATIC_PROCESS_INFO, TARGET_PROCESS_NAME);
                swprintf_s(buffer, 100, TEXT("%lu"), g_targetPID);
                SetDlgItemText(hwnd, IDC_STATIC_PID_INFO, buffer);
                MessageBox(hwnd, TEXT("刷新成功，已找到进程！"), TEXT("提示"), MB_OK | MB_ICONINFORMATION);
            }
            else {
                SetDlgItemText(hwnd, IDC_STATIC_PROCESS_INFO, TEXT("未找到"));
                SetDlgItemText(hwnd, IDC_STATIC_PID_INFO, TEXT("N/A"));
                MessageBox(hwnd, TEXT("未找到Fortnite进程！"), TEXT("提示"), MB_OK | MB_ICONWARNING);
            }
            return (INT_PTR)TRUE;
        }
        }
        break;
    }

    case WM_CLOSE: {
        if (g_isClicking) {
            g_isClicking = FALSE;
            WaitForSingleObject(g_hClickThread, INFINITE);
            CloseHandle(g_hClickThread);
        }
        EndDialog(hwnd, 0);
        return (INT_PTR)TRUE;
    }
    }
    return (INT_PTR)FALSE;
}

// 后台线程
DWORD WINAPI ClickerThread(LPVOID lpParam) {
    int clickCount = 0;
    while (g_isClicking) {
        if (g_targetWindow && IsWindow(g_targetWindow)) {
            SimulateKeyPress(g_targetWindow, g_actionKey);
            clickCount++;

            // 每100次点击输出一次调试信息（可选）
            if (clickCount % 100 == 0) {
                DEBUG_PRINT("已连点 %d 次\n", clickCount);
            }
        }
        else {
            // 窗口无效，尝试重新查找
            g_targetWindow = FindWindowByProcessId(g_targetPID);
        }
        Sleep(50); // 50ms间隔
    }
    return 0;
}

// 模拟按键（使用 PostMessage 后台发送）
void SimulateKeyPress(HWND targetWnd, WORD vkCode) {
    PostMessage(targetWnd, WM_KEYDOWN, vkCode, 0);
    PostMessage(targetWnd, WM_KEYUP, vkCode, 0xC0000000);
}

// 通过进程ID找到窗口句柄（改进版）
HWND FindWindowByProcessId(DWORD processId) {
    HWND hwnd = NULL;
    HWND bestWindow = NULL;

    do {
        hwnd = FindWindowEx(NULL, hwnd, NULL, NULL);
        if (hwnd != NULL) {
            DWORD windowPID;
            GetWindowThreadProcessId(hwnd, &windowPID);
            if (windowPID == processId) {
                // 获取窗口标题
                TCHAR windowTitle[256];
                GetWindowText(hwnd, windowTitle, 256);

                // 检查是否为主窗口
                if (IsWindowVisible(hwnd)) {
                    // 优先选择有标题的窗口
                    if (wcslen(windowTitle) > 0) {
                        bestWindow = hwnd;
                        // 如果标题包含 "Fortnite"，这很可能是主窗口
                        if (wcsstr(windowTitle, TEXT("Fortnite")) != NULL) {
                            return hwnd;
                        }
                    }
                    // 如果没有更好的选择，至少保存一个可见窗口
                    else if (bestWindow == NULL) {
                        bestWindow = hwnd;
                    }
                }
            }
        }
    } while (hwnd != NULL);

    return bestWindow;
}
WORD StringToVirtualKey(const TCHAR* keyName) {
    if (_tcslen(keyName) == 1) {
        TCHAR ch = keyName[0];
        SHORT vk = VkKeyScan(ch);
        if (vk != -1) {
            return LOBYTE(vk);
        }
    }

    if (_wcsicmp(keyName, TEXT("F1")) == 0) return VK_F1;
    if (_wcsicmp(keyName, TEXT("F2")) == 0) return VK_F2;
    if (_wcsicmp(keyName, TEXT("F3")) == 0) return VK_F3;
    if (_wcsicmp(keyName, TEXT("F4")) == 0) return VK_F4;
    if (_wcsicmp(keyName, TEXT("F5")) == 0) return VK_F5;
    if (_wcsicmp(keyName, TEXT("F6")) == 0) return VK_F6;
    if (_wcsicmp(keyName, TEXT("F7")) == 0) return VK_F7;
    if (_wcsicmp(keyName, TEXT("F8")) == 0) return VK_F8;
    if (_wcsicmp(keyName, TEXT("F9")) == 0) return VK_F9;
    if (_wcsicmp(keyName, TEXT("F10")) == 0) return VK_F10;
    if (_wcsicmp(keyName, TEXT("F11")) == 0) return VK_F11;
    if (_wcsicmp(keyName, TEXT("F12")) == 0) return VK_F12;

    if (_wcsicmp(keyName, TEXT("Left")) == 0) return VK_LEFT;
    if (_wcsicmp(keyName, TEXT("Right")) == 0) return VK_RIGHT;
    if (_wcsicmp(keyName, TEXT("Up")) == 0) return VK_UP;
    if (_wcsicmp(keyName, TEXT("Down")) == 0) return VK_DOWN;

    if (_wcsicmp(keyName, TEXT("Enter")) == 0) return VK_RETURN;
    if (_wcsicmp(keyName, TEXT("Space")) == 0) return VK_SPACE;
    if (_wcsicmp(keyName, TEXT("Tab")) == 0) return VK_TAB;
    if (_wcsicmp(keyName, TEXT("Shift")) == 0) return VK_SHIFT;
    if (_wcsicmp(keyName, TEXT("Ctrl")) == 0) return VK_CONTROL;
    if (_wcsicmp(keyName, TEXT("Alt")) == 0) return VK_MENU;

    if (_wcsicmp(keyName, TEXT("PageUp")) == 0) return VK_PRIOR;
    if (_wcsicmp(keyName, TEXT("PageDown")) == 0) return VK_NEXT;
    if (_wcsicmp(keyName, TEXT("Home")) == 0) return VK_HOME;
    if (_wcsicmp(keyName, TEXT("End")) == 0) return VK_END;
    if (_wcsicmp(keyName, TEXT("Insert")) == 0) return VK_INSERT;
    if (_wcsicmp(keyName, TEXT("Delete")) == 0) return VK_DELETE;
    if (_wcsicmp(keyName, TEXT("MouseLeft")) == 0) return VK_LBUTTON;
    if (_wcsicmp(keyName, TEXT("MouseRight")) == 0) return VK_RBUTTON;
    if (_wcsicmp(keyName, TEXT("MouseMiddle")) == 0) return VK_MBUTTON;

    return 0;
}


DWORD FindProcessIdByName(const TCHAR* processName) {
    PROCESSENTRY32 pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32);
    HANDLE hProcessSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (hProcessSnap == INVALID_HANDLE_VALUE) {
        return 0;
    }

    if (Process32First(hProcessSnap, &pe32)) {
        do {
            if (_wcsicmp(pe32.szExeFile, processName) == 0) {
                CloseHandle(hProcessSnap);
                return pe32.th32ProcessID;
            }
        } while (Process32Next(hProcessSnap, &pe32));
    }

    CloseHandle(hProcessSnap);
    return 0;
}