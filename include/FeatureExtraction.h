#ifndef FEATURE_EXTRACTION_H
#define FEATURE_EXTRACTION_H

#include "Common.h"

/**
 * @brief 特征提取模块（纯静态工具类）
 *
 * 提供字符图像的特征提取与模板构建功能：
 * - 将字符归一化为标准尺寸（24×32）
 * - 提取投影特征（水平和垂直）和 HOG 特征
 * - 为字符模板库构建含多种变体的 MatchTemplate 集合
 */
class FeatureExtractor {
public:
    /**
     * 构建匹配模板库：每个模板生成9个变体用于鲁棒匹配
     * @param templates  输入模板二值图列表
     * @return           构建好的 MatchTemplate 列表
     */
    static vector<MatchTemplate> buildMatcherTemplates(const vector<Mat>& templates);

    /**
     * 构建匹配模板库（多模板版），支持一个字符对应多个模板文件
     * @param templates    输入模板二值图列表
     * @param classIndices 每个模板对应的字符类别索引（长度同templates）
     * @return             构建好的 MatchTemplate 列表
     */
    static vector<MatchTemplate> buildMatcherTemplates(const vector<Mat>& templates,
        const vector<int>& classIndices);

    /**
     * 将字符图像归一化为标准匹配尺寸（24×32）
     * @param charImg  输入字符图像
     * @return         归一化后的24×32二值图
     */
    static Mat normalizeCharForMatch(const Mat& charImg);

    /**
     * 构建投影特征（水平投影 + 垂直投影）
     * @param binary  二值图
     * @return        1×(FEAT_H+FEAT_W) 特征向量
     */
    static Mat buildProjectionFeature(const Mat& binary);

    /**
     * 构建 HOG 特征
     * @param binary  二值图
     * @return        HOG 特征向量
     */
    static Mat buildHogFeature(const Mat& binary);

    /**
     * 计算余弦相似度
     */
    static double cosineSimilarity(const Mat& a, const Mat& b);

    /**
     * 生成模板（GDI渲染方式，备用方案）
     */
    static void generateTemplates(const wchar_t* texts[], int count,
        const wstring& fontName, int fontSize, int templateH,
        vector<Mat>& templates, vector<wstring>& labels);

private:
    /**
     * 字符厚度归一化：使笔画粗细与模板接近
     */
    static Mat normalizeThickness(const Mat& charImg);

    /**
     * 二值图平移
     */
    static Mat shiftBinary(const Mat& src, int dx, int dy);
};

#endif // FEATURE_EXTRACTION_H
