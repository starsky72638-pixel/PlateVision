#ifndef UI_H
#define UI_H

#include "Common.h"
#include "PlateDetection.h"
#include "PlatePreprocess.h"
#include "CharacterSegmentation.h"
#include "CharacterRecognition.h"

#include <commdlg.h>
#include <iostream>

// ==================== 应用状态结构体 ====================
#include "Pipeline.h"
struct AppState : Recognition {
    vector<Mat> resultDisplays;
    DisplayMode mode;
    HWND hwnd;
    HWND hBtnOpen, hBtnCorrect, hBtnCrop, hBtnBinary, hBtnSegment, hBtnRecog, hBtnExit;
    int panelX;

    AppState() : mode(MODE_IDLE), hwnd(NULL), panelX(0),
        hBtnOpen(NULL), hBtnCorrect(NULL), hBtnCrop(NULL), hBtnBinary(NULL),
        hBtnSegment(NULL), hBtnRecog(NULL), hBtnExit(NULL) {}
};

/**
 * @brief Win32 GUI 应用主类
 *
 * 封装了完整的窗口生命周期和车牌识别流水线调用。
 * 使用 Win32 API 创建窗口、按钮，并通过 GDI 绘制识别中间结果。
 */
class Application {
public:
    Application();
    ~Application();

    /**
     * 应用入口：注册窗口类、创建窗口、进入消息循环
     * @param hInstance  当前模块实例句柄
     * @return           程序退出码
     */
    int run(HINSTANCE hInstance);

private:
    // ==================== 窗口过程 ====================
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void onCreate(HWND hwnd);
    void onSize();
    void onCommand(int id);
    void onPaint(HDC hdc, RECT& rc);

    // ==================== 绘图辅助 ====================
    void paintResults(HDC hdc, RECT& rc);
    void repositionButtons();
    HBITMAP matToBitmap(const Mat& img);
    void drawImage(HDC hdc, const Mat& img, int x, int y, int maxW, int maxH);
    void drawLabel(HDC hdc, const wchar_t* text, int x, int y, int size, COLORREF color);

    // ==================== 流水线步骤 ====================
    void ensureStep(DisplayMode target);
    wstring openFileDialog();
    Pipeline pipeline;
    AppState m_state;
    HINSTANCE m_hInstance;

};

#endif // UI_H
