#include "PlateDetection.h"

PlateCandidate PlateDetector::detectPlate(const Mat& image, const PlateDetectConfig& cfg) {
    // 1. 预处理
    Mat resized = resizeKeepRatio(image, 1200);
    Mat hsv, gray;
    cvtColor(resized, hsv, COLOR_BGR2HSV);
    cvtColor(resized, gray, COLOR_BGR2GRAY);

    // 2. 基于颜色检测
    vector<PlateCandidate> colorCands = detectByColor(hsv, cfg);

    // 3. 基于边缘检测
    vector<PlateCandidate> edgeCands = detectByEdge(gray, hsv, cfg);

    // Reward plate-sized, horizontal regions with repeated character strokes.
    // Purely solid paint and small chrome strips often win on colour alone.
    auto rank = [&](vector<PlateCandidate>& candidates) {
        for (auto& c : candidates) {
            const Rect box = c.boundingRect;
            Mat bw;
            threshold(gray(box),bw,0,255,THRESH_BINARY | THRESH_OTSU);
            int goodRows = 0;
            for (int y=0; y<bw.rows; ++y) {
                int changes = 0;
                for (int x=1; x<bw.cols; ++x)
                    changes += bw.at<uchar>(y,x) != bw.at<uchar>(y,x-1);
                goodRows += changes >= 10 && changes <= 38;
            }
            double aspect = double(box.width)/box.height;
            double layout = exp(-abs(aspect-3.35)/2);
            double coverage = min(1.,box.width/(.12*gray.cols));
            c.totalScore = coverage*(.35*c.totalScore + .4*goodRows/bw.rows + .25*layout);
        }
    };
    // Search pale green separately so a blue car body cannot merge with the plate.
    Mat pale, saturated;
    inRange(hsv,Scalar(37,24,65),Scalar(88,255,255),pale);
    inRange(hsv,Scalar(37,72,65),Scalar(88,255,255),saturated);
    morphologyEx(pale,pale,MORPH_CLOSE,getStructuringElement(MORPH_RECT,Size(13,5)));
    morphologyEx(pale,pale,MORPH_OPEN,getStructuringElement(MORPH_RECT,Size(7,5)));
    vector<vector<Point>> outlines;
    findContours(pale,outlines,RETR_EXTERNAL,CHAIN_APPROX_SIMPLE);
    for(const auto& points: outlines) {
        Rect box=boundingRect(points);
        double ratio=double(box.width)/box.height;
        if(ratio<1.55 || ratio>6 || box.width<60 || contourArea(points)<box.area()*.46) continue;
        double saturation=double(countNonZero(saturated(box)))/box.area();
        if(saturation<.12) continue;
        PlateCandidate c;
        c.rect=minAreaRect(points);
        c.boundingRect=box;
        c.contour=points;
        c.totalScore=1.2+min(.5,saturation);
        colorCands.push_back(c);
    }
    rank(colorCands);
    rank(edgeCands);

    // 4. 融合并选择最佳候选
    PlateCandidate best = fuseAndSelectBest(colorCands, edgeCands);

    return best;
}

vector<PlateCandidate> PlateDetector::detectByColor(const Mat& hsv, const PlateDetectConfig& cfg) {
    vector<PlateCandidate> candidates;

    // 1. 创建蓝色掩码并精炼
    Mat blueMask = createBlueMask(hsv, cfg);
    Mat refinedMask = refineMask(blueMask, cfg);

    // 2. 查找轮廓
    vector<vector<Point>> contours;
    vector<Vec4i> hierarchy;
    findContours(refinedMask, contours, hierarchy, RETR_EXTERNAL, CHAIN_APPROX_SIMPLE);

    // 3. 筛选轮廓
    for (const auto& contour : contours) {
        double area = contourArea(contour);
        if (area < cfg.minPlateArea || area > cfg.maxPlateArea) continue;

        RotatedRect rrect = minAreaRect(contour);
        Rect brect = boundingRect(contour);
        if (brect.width <= 0 || brect.height <= 0) continue;

        double aspectRatio = max(rrect.size.width, rrect.size.height) /
            min(rrect.size.width, rrect.size.height);
        if (aspectRatio < cfg.minAspectRatio || aspectRatio > cfg.maxAspectRatio) continue;

        double shapeScore = computeShapeScore(contour, brect);
        if (shapeScore < cfg.minRectScore) continue;

        double colorScore = computeColorScore(blueMask, contour);

        PlateCandidate cand;
        cand.rect = rrect;
        cand.contour = contour;
        cand.boundingRect = brect;
        cand.colorScore = colorScore;
        cand.shapeScore = shapeScore;
        cand.totalScore = cfg.weightColor * colorScore + cfg.weightShape * shapeScore;

        candidates.push_back(cand);
    }

    return candidates;
}

vector<PlateCandidate> PlateDetector::detectByEdge(const Mat& gray, const Mat& hsv,
    const PlateDetectConfig& cfg) {
    vector<PlateCandidate> candidates;

    // 1. 高斯模糊
    Mat blurred;
    GaussianBlur(gray, blurred, Size(5, 5), 0);

    // 2. Canny边缘检测
    Mat edges;
    Canny(blurred, edges, cfg.cannyLow, cfg.cannyHigh);

    // 3. 形态学闭运算连接边缘碎片
    Mat kernel = getStructuringElement(MORPH_RECT, Size(15, 5));
    morphologyEx(edges, edges, MORPH_CLOSE, kernel);

    // 4. 查找轮廓
    vector<vector<Point>> contours;
    findContours(edges, contours, RETR_EXTERNAL, CHAIN_APPROX_SIMPLE);

    // 5. 创建蓝色掩码用于颜色评分
    Mat blueMask = createBlueMask(hsv, cfg);

    // 6. 筛选
    for (const auto& contour : contours) {
        double area = contourArea(contour);
        if (area < cfg.minPlateArea || area > cfg.maxPlateArea) continue;

        RotatedRect rrect = minAreaRect(contour);
        Rect brect = boundingRect(contour);
        if (brect.width <= 0 || brect.height <= 0) continue;

        double aspectRatio = max(rrect.size.width, rrect.size.height) /
            min(rrect.size.width, rrect.size.height);
        if (aspectRatio < cfg.minAspectRatio || aspectRatio > cfg.maxAspectRatio) continue;

        double shapeScore = computeShapeScore(contour, brect);
        if (shapeScore < cfg.minRectScore) continue;

        double colorScore = computeColorScore(blueMask, contour);

        PlateCandidate cand;
        cand.rect = rrect;
        cand.contour = contour;
        cand.boundingRect = brect;
        cand.colorScore = colorScore;
        cand.shapeScore = shapeScore;
        cand.totalScore = cfg.weightColor * colorScore + cfg.weightShape * shapeScore;

        candidates.push_back(cand);
    }

    return candidates;
}

PlateCandidate PlateDetector::fuseAndSelectBest(const vector<PlateCandidate>& colorCands,
    const vector<PlateCandidate>& edgeCands, double iouThreshold) {

    // 合并所有候选
    vector<PlateCandidate> allCands;
    allCands.insert(allCands.end(), colorCands.begin(), colorCands.end());
    allCands.insert(allCands.end(), edgeCands.begin(), edgeCands.end());

    if (allCands.empty()) {
        return PlateCandidate();
    }

    // 按综合得分降序排列
    sort(allCands.begin(), allCands.end(),
        [](const PlateCandidate& a, const PlateCandidate& b) {
            return a.totalScore > b.totalScore;
        });

    // 非极大值抑制（NMS）
    vector<PlateCandidate> finalCands;
    vector<bool> suppressed(allCands.size(), false);

    for (size_t i = 0; i < allCands.size(); i++) {
        if (suppressed[i]) continue;
        finalCands.push_back(allCands[i]);

        for (size_t j = i + 1; j < allCands.size(); j++) {
            if (suppressed[j]) continue;

            Rect ri = allCands[i].boundingRect;
            Rect rj = allCands[j].boundingRect;
            Rect intersection = ri & rj;
            double area = ri.area() + rj.area() - intersection.area();
            double iou = (double)intersection.area() / max(1.0, area);

            if (iou > iouThreshold) {
                suppressed[j] = true;
            }
        }
    }

    return finalCands.empty() ? PlateCandidate() : finalCands[0];
}

// ==================== 内部辅助函数 ====================

Mat PlateDetector::createBlueMask(const Mat& hsv, const PlateDetectConfig& cfg) {
    Mat mask1, mask2, mask;
    inRange(hsv, cfg.blueLower1, cfg.blueUpper1, mask1);
    inRange(hsv, cfg.blueLower2, cfg.blueUpper2, mask2);
    bitwise_or(mask1, mask2, mask);
    Mat green;
    inRange(hsv, Scalar(35, 40, 65), Scalar(88, 255, 255), green);
    bitwise_or(mask, green, mask);
    return mask;
}

Mat PlateDetector::refineMask(const Mat& mask, const PlateDetectConfig& cfg) {
    Mat result;
    Mat kernelClose = getStructuringElement(MORPH_RECT,
        Size(cfg.morphCloseSize, 5));
    morphologyEx(mask, result, MORPH_CLOSE, kernelClose);

    Mat kernelOpen = getStructuringElement(MORPH_RECT,
        Size(cfg.morphOpenSize, cfg.morphOpenSize));
    morphologyEx(result, result, MORPH_OPEN, kernelOpen);

    return result;
}

double PlateDetector::computeColorScore(const Mat& blueMask, const vector<Point>& contour) {
    Mat contourMask = Mat::zeros(blueMask.size(), CV_8UC1);
    vector<vector<Point>> contours = { contour };
    drawContours(contourMask, contours, 0, Scalar(255), FILLED);

    Mat blueInContour;
    bitwise_and(blueMask, contourMask, blueInContour);

    double bluePixels = countNonZero(blueInContour);
    double totalPixels = countNonZero(contourMask);
    if (totalPixels < 10) return 0.0;

    return bluePixels / totalPixels;
}

double PlateDetector::computeShapeScore(const vector<Point>& contour, const Rect& boundingRect) {
    double area = contourArea(contour);
    double rectArea = boundingRect.area();
    if (rectArea < 1.0) return 0.0;

    double extent = area / rectArea;

    vector<Point> hull;
    convexHull(contour, hull);
    double hullArea = contourArea(hull);
    double solidity = (hullArea > 0) ? (area / hullArea) : 0.0;

    double score = 0.7 * min(extent, 1.0) + 0.3 * min(solidity, 1.0);
    return score;
}
