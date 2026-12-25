#include "UI.h"

// ==================== 构造/析构 ====================

Application::Application() : m_hInstance(NULL) {
}

Application::~Application() {
}

// ==================== 应用入口 ====================

int Application::run(HINSTANCE hInstance) {
    m_hInstance = hInstance;
    SetConsoleOutputCP(CP_UTF8);
    wcout << L"车牌识别系统 - PlateVision" << endl;

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"PlateRecogWindow";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowW(L"PlateRecogWindow",
        L"车牌识别系统 - PlateVision",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1100, 700,
        NULL, NULL, hInstance, (LPVOID)this);

    if (!hwnd) return 1;

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}

// ==================== 窗口过程 ====================

LRESULT CALLBACK Application::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Application* app = NULL;

    if (msg == WM_NCCREATE) {
        CREATESTRUCT* cs = (CREATESTRUCT*)lp;
        app = (Application*)cs->lpCreateParams;
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)app);
    } else {
        app = (Application*)GetWindowLongPtr(hwnd, GWLP_USERDATA);
    }

    if (app) {
        switch (msg) {
        case WM_CREATE:
            app->onCreate(hwnd);
            return 0;
        case WM_SIZE:
            app->onSize();
            InvalidateRect(hwnd, NULL, TRUE);
            return 0;
        case WM_COMMAND:
            app->onCommand(LOWORD(wp));
            InvalidateRect(hwnd, NULL, TRUE);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            app->onPaint(hdc, rc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

// ==================== 窗口创建 ====================

void Application::onCreate(HWND hwnd) {
    m_state.hwnd = hwnd;

    HFONT hFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");

    RECT rc;
    GetClientRect(hwnd, &rc);
    m_state.panelX = rc.right - 210;
    int bx = m_state.panelX + 10;
    int bw = 190, bh = 40, gap = 6, y = 75;

    auto mkBtn = [&](const wchar_t* text, int id) -> HWND {
        HWND h = CreateWindowW(L"BUTTON", text,
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
            bx, y, bw, bh, hwnd, (HMENU)(UINT_PTR)id, NULL, NULL);
        if (hFont) SendMessage(h, WM_SETFONT, (WPARAM)hFont, TRUE);
        y += bh + gap;
        return h;
    };

    m_state.hBtnOpen    = mkBtn(L"选择图片",     1001);
    m_state.hBtnCorrect = mkBtn(L"畸变矫正",     1002);
    m_state.hBtnCrop    = mkBtn(L"裁剪白边",     1003);
    m_state.hBtnBinary  = mkBtn(L"二值化照片",   1004);
    m_state.hBtnSegment = mkBtn(L"字符分割",     1005);
    m_state.hBtnRecog   = mkBtn(L"显示识别结果", 1006);
    y += 20;
    m_state.hBtnExit    = mkBtn(L"退出程序",     1007);
}

// ==================== 窗口尺寸变化 ====================

void Application::onSize() {
    if (!m_state.hwnd) return;
    RECT rc;
    GetClientRect(m_state.hwnd, &rc);
    m_state.panelX = rc.right - 210;
    int bx = m_state.panelX + 10;
    int bw = 190, bh = 40, gap = 6, y = 75;

    HWND btns[] = {
        m_state.hBtnOpen, m_state.hBtnCorrect, m_state.hBtnCrop,
        m_state.hBtnBinary, m_state.hBtnSegment, m_state.hBtnRecog,
        m_state.hBtnExit
    };
    for (int i = 0; i < 7; i++) {
        if (btns[i]) {
            SetWindowPos(btns[i], NULL, bx, y, bw, bh, SWP_NOZORDER | SWP_SHOWWINDOW);
            y += bh + gap;
        }
    }
}

// ==================== 按钮命令 ====================

void Application::onCommand(int id) {
    switch (id) {
    case 1001: {
        auto fp = openFileDialog();
        if (fp.empty()) break;
        static_cast<Recognition&>(m_state) = pipeline.run(fp);
        m_state.resultDisplays.clear();
        for (const auto& label : m_state.results)
            m_state.resultDisplays.push_back(createResultDisplay(label, label[0] > 127));
        m_state.mode = m_state.display.empty() ? MODE_IDLE : MODE_DETECT;
        if (m_state.status != "ok") {
            wstring msg = L"处理状态  " + wstring(m_state.status.begin(),m_state.status.end());
            if (m_state.status=="templates") msg += L"\n模板缺失，请检查程序旁的 templates 目录。";
            if (m_state.status=="detect") msg += L"\n未定位到车牌，请换一张图片。";
            MessageBoxW(m_state.hwnd,msg.c_str(),L"PlateVision",MB_ICONINFORMATION);
        }
        break;
    }
    case 1002: ensureStep(MODE_CORRECT);  break;
    case 1003: ensureStep(MODE_CROP);     break;
    case 1004: ensureStep(MODE_BINARY);   break;
    case 1005: ensureStep(MODE_SEGMENT);  break;
    case 1006: ensureStep(MODE_RECOGNIZE); break;
    case 1007: PostQuitMessage(0);        break;
    }
}

// ==================== 绘制界面 ====================

void Application::onPaint(HDC hdc, RECT& rc) {
    // 左侧面板（浅灰）
    RECT leftR = { 0, 0, m_state.panelX, rc.bottom };
    HBRUSH hLeftBr = CreateSolidBrush(RGB(245, 245, 248));
    FillRect(hdc, &leftR, hLeftBr);
    DeleteObject(hLeftBr);

    // 右侧面板（白色）
    RECT rightR = { m_state.panelX, 0, rc.right, rc.bottom };
    HBRUSH hRightBr = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(hdc, &rightR, hRightBr);
    DeleteObject(hRightBr);

    // 顶部标题栏（深蓝）
    RECT titleR = { 0, 0, rc.right, 58 };
    HBRUSH hTitleBr = CreateSolidBrush(RGB(30, 60, 120));
    FillRect(hdc, &titleR, hTitleBr);
    DeleteObject(hTitleBr);

    wchar_t title[] = L"PlateVision    /    车牌识别工作台";
    HFONT hTitleFont = CreateFontW(34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
    HFONT hOldFont = (HFONT)SelectObject(hdc, hTitleFont);
    SetTextColor(hdc, RGB(255, 255, 255));
    SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, title, -1, &titleR, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, hOldFont);
    DeleteObject(hTitleFont);

    // 分割线
    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(210, 210, 215));
    HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
    MoveToEx(hdc, m_state.panelX, 58, NULL);
    LineTo(hdc, m_state.panelX, rc.bottom);
    SelectObject(hdc, hOldPen);
    DeleteObject(hPen);

    // 绘制结果
    paintResults(hdc, rc);
}

// ==================== 绘制结果内容 ====================

void Application::paintResults(HDC hdc, RECT& rc) {
    int CW = m_state.panelX - 15;
    int availTop = 70, availBot = rc.bottom - 30;
    int availMid = (availTop + availBot) / 2;

    auto scaledSize = [](int iw, int ih, int maxW, int maxH) -> pair<int, int> {
        double s = min(1.0, min((double)maxW / iw, (double)maxH / ih));
        return { (int)(iw * s), (int)(ih * s) };
    };

    auto drawCenteredLabel = [&](const wchar_t* text, int y, int size, COLORREF c) {
        SetTextColor(hdc, c);
        SetBkMode(hdc, TRANSPARENT);
        HFONT f = CreateFontW(size, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
        auto oldLabel = SelectObject(hdc, f);
        RECT lr = { 15, y, 15 + CW, y + size + 8 };
        DrawTextW(hdc, text, -1, &lr, DT_CENTER | DT_TOP | DT_SINGLELINE);
        SelectObject(hdc,oldLabel);
        DeleteObject(f);
    };

    switch (m_state.mode) {
    case MODE_IDLE:
        drawCenteredLabel(L"选择车辆图片，查看定位、校正、分割与逐字匹配",availMid-14,22,RGB(30,60,120));
        break;

    case MODE_DETECT: {
        int mw = CW - 40, mh = availBot - availTop - 60;
        auto sz = scaledSize(m_state.display.cols, m_state.display.rows, mw, mh);
        int cx = 15 + (CW - sz.first) / 2;
        int cy = availMid - sz.second / 2;
        drawCenteredLabel(L"原图和检测框", cy - 30, 20, RGB(30, 60, 120));
        drawImage(hdc, m_state.display, cx, cy, mw, mh);
        break;
    }
    case MODE_CORRECT: {
        auto sz = scaledSize(m_state.corrected.cols, m_state.corrected.rows,
            CW - 40, min(120, availBot - availTop));
        int cx = 15 + (CW - sz.first) / 2;
        int cy = availMid - sz.second / 2;
        drawCenteredLabel(L"畸变矫正后", cy - 30, 20, RGB(30, 60, 120));
        drawImage(hdc, m_state.corrected, cx, cy, CW - 40, min(120, availBot - availTop));
        break;
    }
    case MODE_CROP: {
        auto sz = scaledSize(m_state.cropped.cols, m_state.cropped.rows,
            CW - 40, min(120, availBot - availTop));
        int cx = 15 + (CW - sz.first) / 2;
        int cy = availMid - sz.second / 2;
        drawCenteredLabel(L"裁剪白边后", cy - 30, 20, RGB(30, 60, 120));
        drawImage(hdc, m_state.cropped, cx, cy, CW - 40, min(120, availBot - availTop));
        break;
    }
    case MODE_BINARY: {
        if (!m_state.binary.empty()) {
            int mh = min(150, availBot - availTop);
            auto sz = scaledSize(m_state.binary.cols, m_state.binary.rows, CW - 40, mh);
            int cx = 15 + (CW - sz.first) / 2;
            int cy = availMid - sz.second / 2;
            drawCenteredLabel(L"二值化结果", cy - 30, 20, RGB(30, 60, 120));
            drawImage(hdc, m_state.binary, cx, cy, CW - 40, mh);
        }
        break;
    }
    case MODE_SEGMENT: {
        int n = (int)min((size_t)8, m_state.characters.size());
        if (n == 0) break;
        int imgH = 120;
        int step = max(12,min(95,(CW-24)/n));
        int totalW = n * step;
        int startX = 15 + (CW - totalW) / 2;
        int startY = availMid - imgH / 2;
        drawCenteredLabel(L"字符分割   /   下方为白色像素垂直投影", startY - 36, 20, RGB(30, 60, 120));
        Mat graph(90, totalW, CV_8UC3, Scalar(48,34,19));
        for(int x=0; x<totalW; ++x) {
            int col=x*m_state.binary.cols/totalW;
            int bars=80*countNonZero(m_state.binary.col(col))/m_state.binary.rows;
            line(graph,Point(x,85),Point(x,85-bars),Scalar(172,210,62));
        }
        drawImage(hdc,graph,startX,startY+imgH+10,totalW,90);
        for (int i = 0; i < n; i++) {
            if (m_state.characters[i].empty()) continue;
            int cx = startX + i * step;
            drawImage(hdc, m_state.characters[i], cx, startY, step-6, imgH);
        }
        break;
    }
    case MODE_RECOGNIZE: {
        int n = (int)min((size_t)8, m_state.resultDisplays.size());
        if (n == 0) break;
        int imgH = 130, lblH = 22, gapH = 5;
        int groupH = imgH + lblH + gapH;
        int step = max(12,min(110,(CW-24)/n));
        int totalW = n * step;
        int startX = 15 + (CW - totalW) / 2;
        int startY = availMid - groupH / 2;
        drawImage(hdc,m_state.cropped,15+(CW-300)/2,startY-132,300,80);
        drawCenteredLabel(L"字符匹配分数（非概率）", startY - 43, 20, RGB(30, 60, 120));
        for (int i = 0; i < n; i++) {
            if (m_state.resultDisplays[i].empty()) continue;
            int cx = startX + i * step;
            drawImage(hdc, m_state.resultDisplays[i], cx, startY, step-6, imgH);
            drawImage(hdc,m_state.characters[i],cx+step/4,startY+imgH+42,step/2,66);
            if (i < (int)m_state.results.size()) {
                wchar_t buf[64];
                swprintf(buf, 64, L"%s %.0f", m_state.results[i].c_str(),
                    m_state.scores[i] * 100);
                RECT lr = { cx, startY + imgH + gapH, cx + step, startY + imgH + gapH + lblH };
                SetTextColor(hdc, RGB(40, 120, 40));
                SetBkMode(hdc, TRANSPARENT);
                HFONT sf = CreateFontW(14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
                auto previous = SelectObject(hdc, sf);
                DrawTextW(hdc, buf, -1, &lr, DT_CENTER | DT_TOP | DT_SINGLELINE);
                SelectObject(hdc,previous);
                DeleteObject(sf);
            }
        }
        break;
    }
    }
}

// ==================== 流水线步骤 ====================

void Application::ensureStep(DisplayMode target) {
    bool ready[] = { true, !m_state.display.empty(), !m_state.corrected.empty(),
        !m_state.cropped.empty(), !m_state.binary.empty(), !m_state.characters.empty(),
        !m_state.resultDisplays.empty() };
    if (ready[target]) m_state.mode = target;
    else MessageBoxW(m_state.hwnd,L"该步骤暂无结果，请检查图片或模板。",L"PlateVision",MB_ICONINFORMATION);
}

wstring Application::openFileDialog() {
    wchar_t file[32768] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_state.hwnd;
    ofn.lpstrFile = file;
    ofn.nMaxFile = 32768;
    ofn.lpstrFilter = L"图片文件\0*.jpg;*.jpeg;*.png;*.bmp;*.tiff;*.tif\0\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&ofn) ? file : L"";
}
// ==================== 按钮重排 ====================

void Application::repositionButtons() {
    if (!m_state.hwnd) return;
    RECT rc;
    GetClientRect(m_state.hwnd, &rc);
    m_state.panelX = rc.right - 210;
    int bx = m_state.panelX + 10;
    int bw = 190, bh = 40, gap = 6, y = 75;

    HWND btns[] = {
        m_state.hBtnOpen, m_state.hBtnCorrect, m_state.hBtnCrop,
        m_state.hBtnBinary, m_state.hBtnSegment, m_state.hBtnRecog,
        m_state.hBtnExit
    };
    for (int i = 0; i < 7; i++) {
        if (btns[i]) {
            SetWindowPos(btns[i], NULL, bx, y, bw, bh, SWP_NOZORDER | SWP_SHOWWINDOW);
            y += bh + gap;
        }
    }
}

// ==================== GDI绘图辅助 ====================

HBITMAP Application::matToBitmap(const Mat& img) {
    if (img.empty()) return NULL;

    Mat bgr;
    if (img.channels() == 1) cvtColor(img, bgr, COLOR_GRAY2BGR);
    else if (img.channels() == 4) cvtColor(img, bgr, COLOR_BGRA2BGR);
    else bgr = img;

    BITMAPINFOHEADER bih = {};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = bgr.cols;
    bih.biHeight = -bgr.rows;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;

    void* pBits = NULL;
    HDC hdc = GetDC(NULL);
    HBITMAP hBmp = CreateDIBSection(hdc, (BITMAPINFO*)&bih,
        DIB_RGB_COLORS, &pBits, NULL, 0);
    ReleaseDC(NULL, hdc);

    if (!hBmp || !pBits) return NULL;

    int dibStride = ((bgr.cols * 24 + 31) / 32) * 4;
    for (int y = 0; y < bgr.rows; y++) {
        memcpy((uchar*)pBits + y * dibStride, bgr.ptr(y), bgr.cols * 3);
    }
    return hBmp;
}

void Application::drawImage(HDC hdc, const Mat& img, int x, int y, int maxW, int maxH) {
    if (img.empty()) return;

    HBITMAP hBmp = matToBitmap(img);
    if (!hBmp) return;

    int iw = img.cols, ih = img.rows;
    double scl = min(1.0, min((double)maxW / iw, (double)maxH / ih));
    int dw = (int)(iw * scl), dh = (int)(ih * scl);

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP hOld = (HBITMAP)SelectObject(memDC, hBmp);
    SetStretchBltMode(hdc, HALFTONE);
    StretchBlt(hdc, x, y, dw, dh, memDC, 0, 0, iw, ih, SRCCOPY);
    SelectObject(memDC, hOld);
    DeleteDC(memDC);
    DeleteObject(hBmp);
}

void Application::drawLabel(HDC hdc, const wchar_t* text, int x, int y, int size, COLORREF color) {
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    HFONT hFont = CreateFontW(size, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
    HFONT hOld = (HFONT)SelectObject(hdc, hFont);
    TextOutW(hdc, x, y, text, (int)wcslen(text));
    SelectObject(hdc, hOld);
    DeleteObject(hFont);
}
