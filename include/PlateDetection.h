#ifndef PLATE_DETECTION_H
#define PLATE_DETECTION_H

#include "Common.h"

/**
 * @brief 车牌定位模块
 *
 * 基于颜色（蓝色HSV掩码）和边缘（Canny）双重特征定位车牌区域，
 * 通过非极大值抑制（NMS）融合两种方法的候选结果，选出最优车牌候选。
 */
class PlateDetector {
public:
    /**
     * 主检测流程：融合颜色 + 边缘特征定位车牌
     * @param image  输入BGR图像
     * @param cfg    检测配置参数
     * @return       最佳车牌候选（area=0表示未检测到）
     */
    PlateCandidate detectPlate(const Mat& image, const PlateDetectConfig& cfg = PlateDetectConfig());

private:
    /**
     * 基于颜色空间特征定位蓝色区域候选
     */
    vector<PlateCandidate> detectByColor(const Mat& hsv, const PlateDetectConfig& cfg);

    /**
     * 基于矩形边缘特征定位候选
     */
    vector<PlateCandidate> detectByEdge(const Mat& gray, const Mat& hsv,
        const PlateDetectConfig& cfg);

    /**
     * 融合颜色和边缘两种方法的候选，去重后返回最优结果
     */
    PlateCandidate fuseAndSelectBest(const vector<PlateCandidate>& colorCands,
        const vector<PlateCandidate>& edgeCands,
        double iouThreshold = 0.5);

    // ---------- 内部辅助函数 ----------

    /**
     * 创建蓝色掩码 - 双范围策略
     */
    static Mat createBlueMask(const Mat& hsv, const PlateDetectConfig& cfg);

    /**
     * 形态学精炼 - 闭运算连接碎片 + 开运算去噪
     */
    static Mat refineMask(const Mat& mask, const PlateDetectConfig& cfg);

    /**
     * 计算轮廓的颜色得分（蓝色像素占比）
     */
    static double computeColorScore(const Mat& blueMask, const vector<Point>& contour);

    /**
     * 计算轮廓的形状得分（矩形度 + 坚实度）
     */
    static double computeShapeScore(const vector<Point>& contour, const Rect& boundingRect);
};

#endif // PLATE_DETECTION_H
