#ifndef PLATE_PREPROCESS_H
#define PLATE_PREPROCESS_H

#include "Common.h"

/**
 * @brief 车牌预处理模块
 *
 * 负责对检测到的车牌区域进行三步处理：
 * 1. 畸变矫正（透视变换）
 * 2. 白色边框裁剪
 * 3. Otsu自动阈值二值化
 */
class PlatePreprocessor {
public:
    /**
     * 透视变换畸变矫正：将倾斜的车牌旋转矩形矫正为正面标准矩形
     * @param srcImage    原始图像
     * @param rrect       检测到的旋转矩形
     * @param scale       图像缩放比例
     * @param plateRatio  标准车牌长宽比，中国蓝牌默认 440/140 ≈ 3.14
     * @return            矫正后的车牌图像
     */
    Mat correctPerspective(const Mat& srcImage, const RotatedRect& rrect,
        double scale, double plateRatio = 3.14);

    /**
     * 裁剪车牌的白色外边框，获取纯蓝色车牌区域
     * @param plateCorrected  畸变矫正后的车牌图像
     * @param margin          保留的安全边距
     * @param extraCrop       额外内缩像素
     * @return                裁剪掉白边后的车牌图像
     */
    Mat cropWhiteBorder(const Mat& plateCorrected, int margin = 0, int extraCrop = 6);

    /**
     * 对裁剪后的车牌进行二值化处理（Otsu自动阈值）
     * @param croppedPlate  裁剪白边后的车牌图像
     * @return              二值化图像（黑底白字）
     */
    Mat binarizePlate(const Mat& croppedPlate);

private:
    /**
     * 对RotatedRect的四角点进行排序：左上、右上、右下、左下
     */
    static void orderPoints(const Point2f* pts, Point2f ordered[4]);

    /**
     * 绘制白色边框检测的可视化效果（调试用）
     */
    Mat drawBorderDetection(const Mat& plateCorrected,
        int left, int right, int top, int bottom);
};

#endif // PLATE_PREPROCESS_H
