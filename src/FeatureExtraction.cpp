#include "FeatureExtraction.h"

vector<MatchTemplate> FeatureExtractor::buildMatcherTemplates(const vector<Mat>& templates) {
    vector<MatchTemplate> matcher;
    //先获取一个3*3的结构用于腐蚀和膨胀
    Mat kernel = getStructuringElement(MORPH_ELLIPSE, Size(3, 3));

    for (int i = 0; i < (int)templates.size(); i++) {
        //分割字符
        Mat base = normalizeCharForMatch(templates[i]);

        //分割出来是空的就进行下一个
        if (base.empty() || countNonZero(base) == 0) continue;

        //把分割出来的放在数组中
        vector<Mat> variants;
        variants.push_back(base);

        Mat dilated, eroded;
        //进行膨胀
        dilate(base, dilated, kernel);
        //进行腐蚀
        erode(base, eroded, kernel);
        //将变粗和变细的放在数组中
        variants.push_back(dilated);
        variants.push_back(eroded);
        //将原图进行向上下左右八个方向的1像素偏差，增强分割的效果
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx == 0 && dy == 0) continue;
                variants.push_back(shiftBinary(base, dx, dy));
            }
        }

        for (const Mat& v : variants) {
            if (v.empty() || countNonZero(v) == 0) continue;
            //提取这张字符图片的特征存入在自定义的结构体中
            MatchTemplate mt;
            //表示这个是第几个字符
            mt.classIdx = i;
            //存循环到的矩阵本身
            mt.binary = v;
            //识别特征向量
            mt.projFeat = buildProjectionFeature(v);
            //用4*4的区块大小计算 HOG 特征值存入向量组中作为另一个识别的特征值
            mt.hogFeat = buildHogFeature(v);
            //计算当前图片的白色像素密度
            mt.density = (double)countNonZero(v) / v.total();
            //将上述的11张都存入向量中
            matcher.push_back(mt);
        }
    }
    return matcher;
}

vector<MatchTemplate> FeatureExtractor::buildMatcherTemplates(const vector<Mat>& templates,
    const vector<int>& classIndices) {
    vector<MatchTemplate> matcher;
    //获取一个3*3的结构元用于腐蚀膨胀
    Mat kernel = getStructuringElement(MORPH_ELLIPSE, Size(3, 3));

    for (int i = 0; i < (int)templates.size(); i++) {
        //分割字符
        Mat base = normalizeCharForMatch(templates[i]);

        //分割字符不是空得就进行下一步
        if (base.empty() || countNonZero(base) == 0) continue;

        //把分割好的字符放入数组
        vector<Mat> variants;
        variants.push_back(base);

        Mat dilated, eroded;
        //进行膨胀
        dilate(base, dilated, kernel);
        //进行腐蚀
        erode(base, eroded, kernel);
        //膨胀和变细的字符放入数组
        variants.push_back(dilated);
        variants.push_back(eroded);
        //把原图和膨胀腐蚀后的左右八个方向做1像素的偏移，加强识别效果
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx == 0 && dy == 0) continue;
                variants.push_back(shiftBinary(base, dx, dy));
            }
        }

        int cls = (i < (int)classIndices.size()) ? classIndices[i] : i;
        for (const Mat& v : variants) {
            if (v.empty() || countNonZero(v) == 0) continue;
            //获取分割的字符图片，放入自定义的结构体
            MatchTemplate mt;
            //表示这是第几个字符（由classIndices指定，支持多模板共享同类）
            mt.classIdx = cls;
            //把循环得到的放进去
            mt.binary = v;
            //识别投影特征
            mt.projFeat = buildProjectionFeature(v);
            //以4*4九宫格为最小单位的 HOG 特征值，是所有特征中占比最大的一个特征值
            mt.hogFeat = buildHogFeature(v);
            //计算当前图片的白色像素密度
            mt.density = (double)countNonZero(v) / v.total();
            //上述11张图片放入容器
            matcher.push_back(mt);
        }
    }
    return matcher;
}

Mat FeatureExtractor::normalizeCharForMatch(const Mat& charImg) {
    // 如果输入图像为空，直接返回空矩阵
    if (charImg.empty()) return Mat();

    Mat gray;
    // 如果已经是单通道灰度图则直接复制，如果是彩色图则转换为灰度图
    if (charImg.channels() == 1) gray = charImg.clone();
    else cvtColor(charImg, gray, COLOR_BGR2GRAY);

    Mat binary;
    // 使用大津法（OTSU）自动阈值进行二值化处理
    threshold(gray, binary, 0, 255, THRESH_BINARY | THRESH_OTSU);

    // Both the segmenter and the bundled glyphs use white foreground.
    // Dense strokes can legitimately occupy more than half the crop.
    if (countNonZero(binary)==0 || countNonZero(binary)==binary.total())
        return Mat::zeros(FEAT_H, FEAT_W, CV_8UC1);
    // 寻找字符的最小外接矩形，裁剪去除四周无用的黑色边缘
    Rect r = boundingRect(binary);
    if (r.area() <= 0) return Mat::zeros(FEAT_H, FEAT_W, CV_8UC1);
    Mat content = binary(r).clone();

    // 规范化字符笔画的粗细
    content = normalizeThickness(content);

    // 计算等比例缩放系数，四周留出 2 像素的边距防止字符贴边
    const int pad = 2;
    int maxW = FEAT_W - pad * 2;
    int maxH = FEAT_H - pad * 2;
    double scale = min((double)maxW / max(1, content.cols),
        (double)maxH / max(1, content.rows));
    int newW = max(1, (int)round(content.cols * scale));
    int newH = max(1, (int)round(content.rows * scale));

    // 缩放字符到计算出的新尺寸
    Mat resized;
    resize(content, resized, Size(newW, newH), 0, 0, INTER_AREA);
    // 缩放后重新二值化，消除边缘产生的模糊灰度像素
    threshold(resized, resized, 128, 255, THRESH_BINARY);

    // 创建一个标准尺寸的纯黑画布，将缩放后的字符复制到正中心（实现居中对齐）
    Mat canvas = Mat::zeros(FEAT_H, FEAT_W, CV_8UC1);
    int offX = (FEAT_W - newW) / 2;
    int offY = (FEAT_H - newH) / 2;
    resized.copyTo(canvas(Rect(offX, offY, newW, newH)));

    // 返回已经完成尺寸归一化、居中对齐、黑底白字的标准图像
    return canvas;
}

Mat FeatureExtractor::buildProjectionFeature(const Mat& binary) {
    // 创建 1 行、56 列（32行 + 24列）的单精度浮点型矩阵特征向量，初始值全为 0
    Mat feat(1, FEAT_H + FEAT_W, CV_32F, Scalar(0));
    // 统计整张图的白色像素总数作为面积，用 max(1, ...) 绝对规避除以零错误
    float area = (float)max(1, countNonZero(binary));

    // 计算水平投影：统计每一行的白色像素数，除以总面积归一化，存入前 32 维
    for (int y = 0; y < FEAT_H; y++) {
        feat.at<float>(0, y) = (float)countNonZero(binary.row(y)) / area;
    }
    // 计算垂直投影：统计每一列的白色像素数，除以总面积归一化，接续存入后 24 维
    for (int x = 0; x < FEAT_W; x++) {
        feat.at<float>(0, FEAT_H + x) = (float)countNonZero(binary.col(x)) / area;
    }

    // 返回构建完毕、具备笔画粗细自适应能力的 56 维几何投影特征向量
    return feat;
}

Mat FeatureExtractor::buildHogFeature(const Mat& binary) {
    static HOGDescriptor hog(
        Size(FEAT_W, FEAT_H),
        Size(8, 8),
        Size(4, 4),
        Size(4, 4),
        9
    );
    vector<float> desc;
    hog.compute(binary, desc, Size(0, 0), Size(0, 0));
    Mat feat(1, (int)desc.size(), CV_32F);
    for (int i = 0; i < (int)desc.size(); i++) {
        feat.at<float>(0, i) = desc[i];
    }
    return feat;
}

double FeatureExtractor::cosineSimilarity(const Mat& a, const Mat& b) {
    double denom = norm(a) * norm(b);
    if (denom < 1e-9) return 0.0;
    return a.dot(b) / denom;
}

Mat FeatureExtractor::normalizeThickness(const Mat& charImg) {
    double density = (double)countNonZero(charImg) / charImg.total();
    Mat result = charImg.clone();

    if (density < 0.10) {
        Mat kernel = getStructuringElement(MORPH_ELLIPSE, Size(3, 3));
        dilate(charImg, result, kernel);
    } else if (density > 0.45) {
        Mat kernel = getStructuringElement(MORPH_ELLIPSE, Size(3, 3));
        erode(charImg, result, kernel);
    }
    return result;
}

Mat FeatureExtractor::shiftBinary(const Mat& src, int dx, int dy) {
    Mat dst = Mat::zeros(src.size(), src.type());
    int srcX = max(0, -dx), srcY = max(0, -dy);
    int dstX = max(0, dx), dstY = max(0, dy);
    int w = src.cols - abs(dx), h = src.rows - abs(dy);
    if (w <= 0 || h <= 0) return dst;
    src(Rect(srcX, srcY, w, h)).copyTo(dst(Rect(dstX, dstY, w, h)));
    return dst;
}

void FeatureExtractor::generateTemplates(const wchar_t* texts[], int count,
    const wstring& fontName, int fontSize, int templateH,
    vector<Mat>& templates, vector<wstring>& labels) {
    templates.clear();
    labels.clear();

    const int SCALE_UP = 3;

    for (int i = 0; i < count; i++) {
        wstring text = texts[i];

        int targetW = (text[0] > 0x7F)
            ? (int)(templateH * 0.85) : (int)(templateH * 0.65);
        int padW = (int)(templateH * 0.1);

        int bigH = templateH * SCALE_UP;
        int bigW = (targetW + padW * 2) * SCALE_UP;
        int bigFontSize = fontSize * SCALE_UP;

        Mat bigImg = renderTextGDI(text, fontName, bigFontSize, bigW, bigH, false);

        Mat bigGray;
        cvtColor(bigImg, bigGray, COLOR_BGR2GRAY);
        GaussianBlur(bigGray, bigGray, Size(3, 3), 0);
        Mat bigBin;
        threshold(bigGray, bigBin, 128, 255, THRESH_BINARY);

        int finalW = targetW + padW * 2;
        Mat binary;
        resize(bigBin, binary, Size(finalW, templateH), 0, 0, INTER_AREA);

        if (binary.empty() || countNonZero(binary) < 5) {
            binary = Mat::zeros(templateH, finalW, CV_8UC1);
            int cx = finalW / 2, cy = templateH / 2;
            int rw = max(3, finalW / 3), rh = max(3, templateH / 3);
            rectangle(binary, Point(cx - rw, cy - rh),
                Point(cx + rw, cy + rh), Scalar(255), FILLED);
        }

        templates.push_back(binary);
        labels.push_back(text);
    }
}
