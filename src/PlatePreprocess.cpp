#include "PlatePreprocess.h"

Mat PlatePreprocessor::correctPerspective(const Mat& srcImage, const RotatedRect& rrect,
    double scale, double plateRatio) {

    // 1. 获取旋转矩形的四个角点
    Point2f srcPts_rotated[4];
    rrect.points(srcPts_rotated);

    // 映射回原始图像坐标系
    Point2f srcPts[4];
    for (int i = 0; i < 4; i++) {
        srcPts[i].x = srcPts_rotated[i].x / (float)scale;
        srcPts[i].y = srcPts_rotated[i].y / (float)scale;
    }

    // 2. 对四个角点排序
    Point2f orderedSrc[4];
    orderPoints(srcPts, orderedSrc);

    // 3. 计算目标矩形的宽度和高度
    float w1 = (float)norm(orderedSrc[1] - orderedSrc[0]);
    float w2 = (float)norm(orderedSrc[2] - orderedSrc[3]);
    int dstWidth = max(20, (int)max(w1, w2));

    float h1 = (float)norm(orderedSrc[3] - orderedSrc[0]);
    float h2 = (float)norm(orderedSrc[2] - orderedSrc[1]);
    int dstHeight = max(20, (int)max(h1, h2));

    // 按标准车牌比例调整
    double currentRatio = (double)dstWidth / dstHeight;
    if (currentRatio < plateRatio) {
        dstWidth = (int)(dstHeight * plateRatio);
    } else {
        dstHeight = (int)(dstWidth / plateRatio);
    }

    // 4. 定义目标矩形的四个角点
    Point2f dstPts[4] = {
        Point2f(0, 0),
        Point2f((float)(dstWidth - 1), 0),
        Point2f((float)(dstWidth - 1), (float)(dstHeight - 1)),
        Point2f(0, (float)(dstHeight - 1))
    };

    // 5. 计算透视变换矩阵并矫正
    Mat perspectiveMatrix = getPerspectiveTransform(orderedSrc, dstPts);
    Mat corrected;
    warpPerspective(srcImage, corrected, perspectiveMatrix,
        Size(dstWidth, dstHeight), INTER_LINEAR, BORDER_CONSTANT, Scalar(0, 0, 0));

    return corrected;
}

Mat PlatePreprocessor::cropWhiteBorder(const Mat& plateCorrected, int margin, int extraCrop) {
    if (plateCorrected.empty()) return Mat();

    int h = plateCorrected.rows;
    int w = plateCorrected.cols;

    // 1. 转换到HSV空间检测白色
    Mat hsv;
    cvtColor(plateCorrected, hsv, COLOR_BGR2HSV);

    Mat whiteMask;
    inRange(hsv, Scalar(0, 0, 150), Scalar(180, 45, 255), whiteMask);

    // 2. 形态学闭运算连接白色边框碎片
    Mat kernel = getStructuringElement(MORPH_RECT, Size(5, 5));
    morphologyEx(whiteMask, whiteMask, MORPH_CLOSE, kernel);

    // 3. 从四周向中心扫描，找到白色→非白色的边界
    int left = 0, right = w - 1, top = 0, bottom = h - 1;

    for (int x = 0; x < w / 2; x++) {
        int whiteCount = 0;
        for (int y = 0; y < h; y++) {
            if (whiteMask.at<uchar>(y, x) > 0) whiteCount++;
        }
        double ratio = (double)whiteCount / h;
        if (ratio < 0.15) { left = x; break; }
    }

    for (int x = w - 1; x > w / 2; x--) {
        int whiteCount = 0;
        for (int y = 0; y < h; y++) {
            if (whiteMask.at<uchar>(y, x) > 0) whiteCount++;
        }
        double ratio = (double)whiteCount / h;
        if (ratio < 0.15) { right = x; break; }
    }

    for (int y = 0; y < h / 2; y++) {
        int whiteCount = 0;
        for (int x = 0; x < w; x++) {
            if (whiteMask.at<uchar>(y, x) > 0) whiteCount++;
        }
        double ratio = (double)whiteCount / w;
        if (ratio < 0.15) { top = y; break; }
    }

    for (int y = h - 1; y > h / 2; y--) {
        int whiteCount = 0;
        for (int x = 0; x < w; x++) {
            if (whiteMask.at<uchar>(y, x) > 0) whiteCount++;
        }
        double ratio = (double)whiteCount / w;
        if (ratio < 0.15) { bottom = y; break; }
    }

    // 4. 向内额外裁剪
    left   = min(left  + margin + extraCrop, w / 4);
    right  = max(right - margin - extraCrop, w * 3 / 4);
    top    = min(top   + margin + extraCrop, h / 4);
    bottom = max(bottom - margin - extraCrop, h * 3 / 4);

    if (left >= right || top >= bottom) {
        return plateCorrected.clone();
    }

    Rect cropRect(left, top, right - left, bottom - top);
    cropRect &= Rect(0, 0, w, h);

    return plateCorrected(cropRect).clone();
}

Mat PlatePreprocessor::binarizePlate(const Mat& croppedPlate) {
    if (croppedPlate.empty()) return Mat();

    Mat gray;
    cvtColor(croppedPlate, gray, COLOR_BGR2GRAY);

    Mat blurred;
    GaussianBlur(gray, blurred, Size(5, 5), 0);

    Mat binary;
    threshold(blurred, binary, 0, 255, THRESH_BINARY | THRESH_OTSU);

    Mat kernel = getStructuringElement(MORPH_RECT, Size(2, 2));
    morphologyEx(binary, binary, MORPH_OPEN, kernel);

    return binary;
}

// ==================== 内部辅助函数 ====================

void PlatePreprocessor::orderPoints(const Point2f* pts, Point2f ordered[4]) {
    Point2f points[4];
    for (int i = 0; i < 4; i++) points[i] = pts[i];
    sort(points, points + 4, [](const Point2f& a, const Point2f& b) {
        return a.y < b.y;
    });

    Point2f top[2] = { points[0], points[1] };
    sort(top, top + 2, [](const Point2f& a, const Point2f& b) {
        return a.x < b.x;
    });
    ordered[0] = top[0];
    ordered[1] = top[1];

    Point2f bottom[2] = { points[2], points[3] };
    sort(bottom, bottom + 2, [](const Point2f& a, const Point2f& b) {
        return a.x > b.x;
    });
    ordered[2] = bottom[0];
    ordered[3] = bottom[1];
}

Mat PlatePreprocessor::drawBorderDetection(const Mat& plateCorrected,
    int left, int right, int top, int bottom) {
    Mat vis = plateCorrected.clone();
    Scalar lineColor(0, 255, 255);
    int thickness = 2;

    if (left > 0) line(vis, Point(left, 0), Point(left, vis.rows - 1), lineColor, thickness);
    if (right < vis.cols - 1) line(vis, Point(right, 0), Point(right, vis.rows - 1), lineColor, thickness);
    if (top > 0) line(vis, Point(0, top), Point(vis.cols - 1, top), lineColor, thickness);
    if (bottom < vis.rows - 1) line(vis, Point(0, bottom), Point(vis.cols - 1, bottom), lineColor, thickness);

    return vis;
}
