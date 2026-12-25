#ifndef COMMON_H
#define COMMON_H

#define _CRT_SECURE_NO_WARNINGS

#include <opencv2/opencv.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include <opencv2/highgui/highgui.hpp>
#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>

using namespace cv;
using namespace std;

// ==================== 配置参数结构体 ====================
struct PlateDetectConfig {
    // HSV蓝色范围（OpenCV中 H∈[0,180], S∈[0,255], V∈[0,255]）
    Scalar blueLower1 = Scalar(100, 43, 46);
    Scalar blueUpper1 = Scalar(124, 255, 255);
    Scalar blueLower2 = Scalar(90, 50, 50);
    Scalar blueUpper2 = Scalar(135, 255, 255);

    // 形态学操作
    int morphCloseSize = 17;
    int morphOpenSize = 5;

    // Canny边缘检测
    int cannyLow = 50;
    int cannyHigh = 200;

    // 轮廓筛选
    double minPlateArea = 500.0;
    double maxPlateArea = 500000.0;
    double minAspectRatio = 1.8;
    double maxAspectRatio = 5.5;
    double minRectScore = 0.6;

    // 候选评分权重
    double weightColor = 0.5;
    double weightShape = 0.5;
};

// ==================== 候选车牌结构体 ====================
struct PlateCandidate {
    RotatedRect rect;
    vector<Point> contour;
    double colorScore;
    double shapeScore;
    double totalScore;
    Rect boundingRect;

    PlateCandidate() : colorScore(0), shapeScore(0), totalScore(0) {}
};

// ==================== 匹配模板结构体 ====================
const int FEAT_W = 24;
const int FEAT_H = 32;

struct MatchTemplate {
    int classIdx;
    Mat binary;
    Mat projFeat;
    Mat hogFeat;
    double density;
};

// ==================== 界面显示模式枚举 ====================
enum DisplayMode {
    MODE_IDLE = 0,
    MODE_DETECT,
    MODE_CORRECT,
    MODE_CROP,
    MODE_BINARY,
    MODE_SEGMENT,
    MODE_RECOGNIZE
};

// ==================== 字符集常量 ====================
extern const wchar_t* PROVINCES[];
extern const int PROVINCE_COUNT;

extern const wchar_t* LETTERS[];
extern const int LETTER_COUNT;

extern const wchar_t* DIGITS[];
extern const int DIGIT_COUNT;

extern const wchar_t* ALPHANUM[];
extern const int ALPHANUM_COUNT;

// ==================== 公共工具函数 ====================

/**
 * 等比例缩放图像，使最长边不超过 maxDim
 */
Mat resizeKeepRatio(const Mat& src, int maxDim = 1200);

/**
 * 使用 Windows GDI 将文字渲染为 OpenCV Mat（BGR 格式）
 * @param text      要渲染的文本（宽字符）
 * @param fontName  字体名称
 * @param fontSize  字体大小
 * @param width     画布宽度
 * @param height    画布高度
 * @param blackText true=黑字白底, false=白字黑底
 * @return          BGR格式Mat
 */
Mat renderTextGDI(const wstring& text, const wstring& fontName,
    int fontSize, int width, int height, bool blackText = false);

/**
 * 生成识别结果展示图
 * @param text       识别结果文本
 * @param isChinese  是否中文
 * @param imgSize    画布尺寸
 * @return           展示用Mat
 */
Mat createResultDisplay(const wstring& text, bool isChinese, int imgSize = 120);

#endif // COMMON_H
