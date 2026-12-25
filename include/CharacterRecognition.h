#ifndef CHARACTER_RECOGNITION_H
#define CHARACTER_RECOGNITION_H

#include "Common.h"
#include "FeatureExtraction.h"

/**
 * @brief 字符识别模块（有状态，缓存模板匹配器）
 *
 * 负责加载字符模板图片，构建匹配器，并对分割后的7 或 8 个字符
 * 进行模板匹配识别。内部缓存了省份、字母、数字字母混合
 * 三组匹配器，避免每次识别重复构建。
 */
class CharacterRecognizer {
public:
    CharacterRecognizer();
    ~CharacterRecognizer();

    /**
     * 字符识别主入口
     * @param characters  分割后的7字符二值图
     * @param results     输出：7个识别结果文本
     * @param scores      输出：7个识别结果的置信度 [0,1]
     * @return            识别是否成功
     */
    bool recognizeCharacters(const vector<Mat>& characters,
        vector<wstring>& results, vector<double>& scores);

    /**
     * 从文件加载模板并初始化匹配器
     * @param dir  模板目录路径
     * @param templateH  模板统一高度
     */
    void loadTemplates(const wstring& dir, int templateH);

    /**
     * 检查是否已初始化
     */
    bool isInitialized() const { return m_initialized; }

private:
    /**
     * 从文件加载模板并预处理为白字黑底二值图
     * 每个字符可对应多个模板文件（如 京.jpg、京_2.png），
     * 共享同一个 classIdx 以支持多模板匹配
     */
    void loadTemplatesFromFiles(const wchar_t* templateNames[], int count,
        const wstring& templateDir, int templateH,
        vector<Mat>& templates, vector<int>& classIndices);

    /**
     * 字符匹配评分
     */
    double calcMatchScore(const Mat& sample, const Mat& sampleProj,
        const Mat& sampleHog, double sampleDensity,
        const MatchTemplate& templ);

    /**
     * 单字符匹配
     * @param charImg  输入字符图像
     * @param matcher  匹配模板库
     * @param score    输出：匹配置信度
     * @return         匹配到的模板类别索引
     */
    int matchCharacter(const Mat& charImg,
        const vector<MatchTemplate>& matcher, double& score, vector<double>* ranks = nullptr);

    // 缓存的匹配器
    vector<MatchTemplate> m_provinceMatcher;
    vector<MatchTemplate> m_letterMatcher;
    vector<MatchTemplate> m_alphanumMatcher;

    // 缓存的标签
    vector<wstring> m_provLabels;
    vector<wstring> m_lettLabels;
    vector<wstring> m_alnuLabels;

    bool m_initialized;
};

#endif // CHARACTER_RECOGNITION_H
