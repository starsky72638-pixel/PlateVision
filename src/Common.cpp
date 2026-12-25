#include "Common.h"

// 字符集常量定义 
const wchar_t* PROVINCES[] = {
    L"京",L"津",L"冀",L"晋",L"蒙",L"辽",L"吉",L"黑",
    L"沪",L"苏",L"浙",L"皖",L"闽",L"赣",L"鲁",L"豫",
    L"鄂",L"湘",L"粤",L"桂",L"琼",L"渝",L"川",L"贵",
    L"云",L"藏",L"陕",L"甘",L"青",L"宁",L"新"
};
const int PROVINCE_COUNT = 31;

const wchar_t* LETTERS[] = {
    L"A",L"B",L"C",L"D",L"E",L"F",L"G",L"H",
    L"J",L"K",L"L",L"M",L"N",L"P",L"Q",L"R",
    L"S",L"T",L"U",L"V",L"W",L"X",L"Y",L"Z"
};
const int LETTER_COUNT = 24;

const wchar_t* DIGITS[] = {
    L"0",L"1",L"2",L"3",L"4",L"5",L"6",L"7",L"8",L"9"
};
const int DIGIT_COUNT = 10;

const wchar_t* ALPHANUM[] = {
    L"0",L"1",L"2",L"3",L"4",L"5",L"6",L"7",L"8",L"9",
    L"A",L"B",L"C",L"D",L"E",L"F",L"G",L"H",
    L"J",L"K",L"L",L"M",L"N",L"P",L"Q",L"R",
    L"S",L"T",L"U",L"V",L"W",L"X",L"Y",L"Z"
};
const int ALPHANUM_COUNT = 34;


//限制图像大小
Mat resizeKeepRatio(const Mat& src, int maxDim) {
    int h = src.rows, w = src.cols;
    if (max(h, w) <= maxDim) return src.clone();

    double scale = (double)maxDim / max(h, w);
    Mat dst;
    resize(src, dst, Size(int(w * scale), int(h * scale)));
    return dst;
}
//ui字体模板设置
Mat renderTextGDI(const wstring& text, const wstring& fontName,
    int fontSize, int width, int height, bool blackText) {

    width = max(width, 10);
    height = max(height, 10);

    COLORREF bgColor = blackText ? RGB(255, 255, 255) : RGB(0, 0, 0);
    COLORREF textColor = blackText ? RGB(0, 0, 0) : RGB(255, 255, 255);

    BITMAPINFOHEADER bih = {};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = width;
    bih.biHeight = -height;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;

    HDC hdcScreen = GetDC(NULL);
    if (!hdcScreen) {
        return Mat(height, width, CV_8UC3, Scalar(0, 0, 0));
    }

    HDC hdc = CreateCompatibleDC(hdcScreen);
    if (!hdc) {
        ReleaseDC(NULL, hdcScreen);
        return Mat(height, width, CV_8UC3, Scalar(0, 0, 0));
    }

    void* pBits = NULL;
    HBITMAP hBitmap = CreateDIBSection(hdc, (BITMAPINFO*)&bih,
        DIB_RGB_COLORS, &pBits, NULL, 0);
    if (!hBitmap || !pBits) {
        DeleteDC(hdc);
        ReleaseDC(NULL, hdcScreen);
        return Mat(height, width, CV_8UC3, Scalar(0, 0, 0));
    }

    HBITMAP hOldBmp = (HBITMAP)SelectObject(hdc, hBitmap);

    RECT rect = { 0, 0, width, height };
    HBRUSH hBgBrush = CreateSolidBrush(bgColor);
    FillRect(hdc, &rect, hBgBrush);
    DeleteObject(hBgBrush);

    HFONT hFont = CreateFontW(
        fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        fontName.c_str());
    if (!hFont) {
        hFont = CreateFontW(
            fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
            L"Arial");
    }

    HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);
    SetTextColor(hdc, textColor);
    SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, text.c_str(), -1, &rect,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    Mat result(height, width, CV_8UC3);
    int dibStride = ((width * 24 + 31) / 32) * 4;
    for (int y = 0; y < height; y++) {
        memcpy(result.ptr(y), (uchar*)pBits + y * dibStride, width * 3);
    }

    SelectObject(hdc, hOldFont);
    SelectObject(hdc, hOldBmp);
    DeleteObject(hFont);
    DeleteObject(hBitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, hdcScreen);

    return result;
}
//ui字体设置
Mat createResultDisplay(const wstring& text, bool isChinese, int imgSize) {
    wstring fontName = isChinese ? L"宋体" : L"Times New Roman";
    int fontSize = isChinese ? (int)(imgSize * 0.6) : (int)(imgSize * 0.5);
    return renderTextGDI(text, fontName, fontSize, imgSize, imgSize, true);
}
