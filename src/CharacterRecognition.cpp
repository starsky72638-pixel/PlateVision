#include "Pipeline.h"

CharacterRecognizer::CharacterRecognizer() : m_initialized(false) {
}

CharacterRecognizer::~CharacterRecognizer() {
}

void CharacterRecognizer::loadTemplates(const wstring& dir, int templateH) {
    // 清空旧数据
    vector<Mat> pTemplates, lTemplates, aTemplates;
    vector<int> pClassIdx, lClassIdx, aClassIdx;

    // 从文件加载模板（支持每字符多模板）
    loadTemplatesFromFiles(PROVINCES, PROVINCE_COUNT, dir, templateH,
        pTemplates, pClassIdx);
    loadTemplatesFromFiles(LETTERS, LETTER_COUNT, dir, templateH,
        lTemplates, lClassIdx);
    loadTemplatesFromFiles(ALPHANUM, ALPHANUM_COUNT, dir, templateH,
        aTemplates, aClassIdx);

    // 构建匹配器（传入类别索引，使同字符多模板共享一个类别）
    m_provinceMatcher = FeatureExtractor::buildMatcherTemplates(pTemplates, pClassIdx);
    m_letterMatcher = FeatureExtractor::buildMatcherTemplates(lTemplates, lClassIdx);
    m_alphanumMatcher = FeatureExtractor::buildMatcherTemplates(aTemplates, aClassIdx);

    // 从字符集数组重建标签（保证索引与 classIdx 一致）
    m_provLabels.clear();
    for (int i = 0; i < PROVINCE_COUNT; i++) m_provLabels.push_back(PROVINCES[i]);
    m_lettLabels.clear();
    for (int i = 0; i < LETTER_COUNT; i++) m_lettLabels.push_back(LETTERS[i]);
    m_alnuLabels.clear();
    for (int i = 0; i < ALPHANUM_COUNT; i++) m_alnuLabels.push_back(ALPHANUM[i]);

    auto complete = [](const vector<MatchTemplate>& bank, int count) {
        for (int id = 0; id < count; ++id)
            if (none_of(bank.begin(), bank.end(), [id](const auto& t){return t.classIdx == id;}))
                return false;
        return true;
    };
    m_initialized = complete(m_provinceMatcher, PROVINCE_COUNT)
        && complete(m_letterMatcher, LETTER_COUNT) && complete(m_alphanumMatcher, ALPHANUM_COUNT);
}

bool CharacterRecognizer::recognizeCharacters(const vector<Mat>& characters,
    vector<wstring>& results, vector<double>& scores) {

    results.clear();
    scores.clear();

    if (characters.size() != 7 && characters.size() != 8) return false;
    if (!m_initialized) return false;

    double sc;
    int idx;

    // 第1位：省简称
    idx = matchCharacter(characters[0], m_provinceMatcher, sc);
    results.push_back(idx >= 0 && idx < (int)m_provLabels.size() ? m_provLabels[idx] : L"?");
    scores.push_back(sc);

    // 第2位：字母
    idx = matchCharacter(characters[1], m_letterMatcher, sc);
    results.push_back(idx >= 0 && idx < (int)m_lettLabels.size() ? m_lettLabels[idx] : L"?");
    scores.push_back(sc);

    vector<vector<double>> ranks(characters.size());
    for (int i = 2; i < (int)characters.size(); i++) {
        idx = matchCharacter(characters[i], m_alphanumMatcher, sc, &ranks[i]);
        results.push_back(idx >= 0 && idx < (int)m_alnuLabels.size() ? m_alnuLabels[idx] : L"?");
        scores.push_back(sc);
    }

    // Small green plate hypothesis: energy marker, alphanumeric, four digits.
    // Compete against the unrestricted reading. Never complete a missing glyph.
    if (results.size()==8 && find(results.begin(),results.end(),L"?")==results.end()) {
        const wstring marker=L"DF";
        const wstring digit=L"0123456789";
        auto propose = [&](int pos, const wstring& allowed) {
            int best=-1;
            for(int k=0;k<(int)ranks[pos].size();++k) {
                if (allowed.find(m_alnuLabels[k])==wstring::npos) continue;
                if (best<0 || ranks[pos][k]>ranks[pos][best]) best=k;
            }
            return best;
        };
        vector<int> choice(8,-1);
        choice[2]=propose(2,marker);
        for(int i=4;i<8;++i) choice[i]=propose(i,digit);
        double penalty=0;
        for(int i=2;i<8;++i) {
            if(i==3) continue;
            const auto& row=ranks[i];
            if(choice[i]<0 || row[choice[i]]<.40) return true;
            double gap=*max_element(row.begin(),row.end())-row[choice[i]];
            if(gap>.16) return true;
            penalty+=gap;
        }
        if(penalty<=.24) {
            for(int i=2;i<8;++i) {
                if(i==3 || results[i]==m_alnuLabels[choice[i]]) continue;
                results[i]=m_alnuLabels[choice[i]];
                scores[i]=min(scores[i],.65*ranks[i][choice[i]]);
            }
        }
    }

    return true;
}

// ==================== 私有方法 ====================

void CharacterRecognizer::loadTemplatesFromFiles(const wchar_t* templateNames[], int count,
    const wstring& templateDir, int templateH,
    vector<Mat>& templates, vector<int>& classIndices) {

    templates.clear();
    classIndices.clear();

    for (int i = 0; i < count; i++) {
        wstring wname = templateNames[i];
        wstring searchPattern = templateDir + L"/" + wname + L"*";

        WIN32_FIND_DATAW findData;
        HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &findData);
        if (hFind == INVALID_HANDLE_VALUE) {
            wcout << L"  warn: no template for " << wname << endl;
            continue;
        }

        int fileCount = 0;
        do {
            wstring fname = findData.cFileName;
            if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;

            // 检查文件扩展名（不区分大小写）
            size_t dotPos = fname.rfind(L'.');
            if (dotPos == wstring::npos) continue;
            wstring ext = fname.substr(dotPos);
            if (ext != L".jpg" && ext != L".JPG" && ext != L".jpeg" && ext != L".JPEG"
                && ext != L".png" && ext != L".PNG") continue;

            wstring wpath = templateDir + L"/" + fname;

            Mat img = readImage(wpath, IMREAD_GRAYSCALE);
            if (img.empty()) {
                wcout << L"  warn: cannot load " << wpath << endl;
                continue;
            }

            Mat binary;
            threshold(img, binary, 0, 255, THRESH_BINARY | THRESH_OTSU);

            Rect contentRect = boundingRect(binary);
            if (contentRect.area() <= 0) continue;
            Mat cropped = binary(contentRect).clone();

            double scale = (double)templateH / cropped.rows;
            int newW = max(3, (int)(cropped.cols * scale));
            Mat resized;
            resize(cropped, resized, Size(newW, templateH), 0, 0, INTER_AREA);
            threshold(resized, resized, 128, 255, THRESH_BINARY);

            templates.push_back(resized);
            classIndices.push_back(i);
            fileCount++;
        } while (FindNextFileW(hFind, &findData) != 0);
        FindClose(hFind);

        if (fileCount == 0) {
            wcout << L"  warn: no valid template file for " << wname << endl;
        }
    }
}

int CharacterRecognizer::matchCharacter(const Mat& charImg,
    const vector<MatchTemplate>& matcher, double& score, vector<double>* ranks) {

    if (matcher.empty() || charImg.empty()) {
        score = 0;
        return -1;
    }

    Mat sample = FeatureExtractor::normalizeCharForMatch(charImg);
    if (sample.empty() || countNonZero(sample) == 0) {
        score = 0;
        return -1;
    }

    Mat sampleProj = FeatureExtractor::buildProjectionFeature(sample);
    Mat sampleHog = FeatureExtractor::buildHogFeature(sample);
    double sampleDensity = (double)countNonZero(sample) / sample.total();

    // Enclosed counters distinguish glyphs such as D and 8.
    auto holes=[](const Mat& glyph) {
        vector<vector<Point>> contours;
        vector<Vec4i> hierarchy;
        findContours(glyph, contours, hierarchy, RETR_CCOMP, CHAIN_APPROX_SIMPLE);
        int count=0;
        for(size_t i=0;i<contours.size();++i)
            if(hierarchy[i][3]>=0 && contourArea(contours[i])>8) ++count;
        return count;
    };
    int counters=holes(sample);
    // 按类别统计最高分
    vector<double> bestByClass;
    int maxClassIdx = 0;
    for (const auto& t : matcher) {
        maxClassIdx = max(maxClassIdx, t.classIdx);
    }
    bestByClass.assign(maxClassIdx + 1, -1e9);

    for (const auto& t : matcher) {
        double s = calcMatchScore(sample, sampleProj, sampleHog, sampleDensity, t);
        if (&matcher != &m_provinceMatcher && counters != holes(t.binary)) s -= .075;
        bestByClass[t.classIdx] = max(bestByClass[t.classIdx], s);
    }

    if (ranks) *ranks = bestByClass;
    // 找最高分和次高分
    int bestIdx = 0;
    double bestScore = -1e9, secondScore = -1e9;
    for (int i = 0; i < (int)bestByClass.size(); i++) {
        double s = bestByClass[i];
        if (s > bestScore) {
            secondScore = bestScore;
            bestScore = s;
            bestIdx = i;
        } else if (s > secondScore) {
            secondScore = s;
        }
    }

    // 计算置信度
    double margin = max(0.0, bestScore - secondScore);
    score = max(0.0, min(0.99, 0.65 * bestScore + 0.35 * min(1.0, margin * 4.0)));

    return score > 0 ? bestIdx : -1;
}

double CharacterRecognizer::calcMatchScore(const Mat& sample, const Mat& sampleProj,
    const Mat& sampleHog, double sampleDensity, const MatchTemplate& templ) {

    Mat interMat, unionMat, xorMat;
    bitwise_and(sample, templ.binary, interMat);
    bitwise_or(sample, templ.binary, unionMat);
    bitwise_xor(sample, templ.binary, xorMat);

    double interArea = (double)countNonZero(interMat);
    double unionArea = (double)max(1, countNonZero(unionMat));
    double xorRatio = 1.0 - (double)countNonZero(xorMat) / sample.total();
    double iou = interArea / unionArea;
    double projSim = FeatureExtractor::cosineSimilarity(sampleProj, templ.projFeat);
    double hogSim = FeatureExtractor::cosineSimilarity(sampleHog, templ.hogFeat);
    double densityPenalty = min(1.0, abs(sampleDensity - templ.density) * 4.0);

    return 0.42 * hogSim + 0.28 * projSim + 0.20 * iou + 0.15 * xorRatio - 0.05 * densityPenalty;
}
