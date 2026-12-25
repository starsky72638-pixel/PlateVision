#include "Pipeline.h"
#include <fstream>
#include <cstdlib>
namespace fs = std::filesystem;

Mat readImage(const fs::path& path, int mode) {
    ifstream file(path, ios::binary);
    vector<uchar> data((istreambuf_iterator<char>(file)), {});
    if (data.empty()) return {};
    try { return imdecode(data, mode); }
    catch (const cv::Exception&) { return {}; }
}

bool Pipeline::load() {
    wchar_t exe[32768] = {};
    GetModuleFileNameW(nullptr, exe, 32768);
    auto dir = fs::path(exe).parent_path() / "templates";
    if (auto overrideDir = _wgetenv(L"PLATE_TEMPLATES")) dir = overrideDir;
    recognizer.loadTemplates(dir.wstring(), 48);
    return recognizer.isInitialized();
}

Recognition Pipeline::run(const fs::path& path, bool fixed, int lastStep) {
    Recognition r;
    try {
        r.original = readImage(path, IMREAD_COLOR);
        if (r.original.empty()) return r;
        r.display = r.original.clone();
        r.status = "detect";
        auto best = detector.detectPlate(r.original, PlateDetectConfig{});
        if (best.boundingRect.empty()) return r;
        double scale = min(1., 1200. / max(r.original.rows, r.original.cols));
        auto b = best.boundingRect;
        r.box = Rect(cvRound(b.x/scale), cvRound(b.y/scale),
                     cvRound(b.width/scale), cvRound(b.height/scale)) &
                Rect(0,0,r.original.cols,r.original.rows);
        rectangle(r.display, r.box, Scalar(60,220,145), 3);
        if (lastStep == 1) { r.status="ok"; return r; }
        r.status = "correct";
        r.corrected = preprocessor.correctPerspective(r.original, best.rect, scale);
        if (r.corrected.empty()) return r;
        if (lastStep == 2) { r.status="ok"; return r; }
        r.cropped = preprocessor.cropWhiteBorder(r.corrected);
        if (r.cropped.empty()) return r;
        if (r.cropped.cols < r.corrected.cols*.8 || r.cropped.rows < r.corrected.rows*.65)
            r.cropped = r.corrected.clone();
        if (lastStep == 3) { r.status="ok"; return r; }
        r.status = "segment";
        Mat hsv, green;
        cvtColor(r.cropped,hsv,COLOR_BGR2HSV);
        inRange(hsv,Scalar(35,40,65),Scalar(88,255,255),green);
        bool greenPlate = countNonZero(green) > green.total() * .18;
        r.slots = !fixed && greenPlate ? 8 : 7;
        if (r.cropped.cols<220)
            resize(r.cropped,r.cropped,Size(),240./r.cropped.cols,240./r.cropped.cols,INTER_CUBIC);
        r.binary = preprocessor.binarizePlate(r.cropped);
        if (greenPlate && !fixed) {
            Mat gray;
            cvtColor(r.cropped,gray,COLOR_BGR2GRAY);
            threshold(gray,r.binary,0,255,THRESH_BINARY_INV|THRESH_OTSU);
        }
        if (lastStep == 4) { r.status="ok"; return r; }
        if (!segmenter.segmentCharacters(r.binary,r.characters,r.slots,fixed)) return r;
        if (lastStep == 5) { r.status="ok"; return r; }
        r.status = "templates";
        if (!recognizer.isInitialized() && !load()) return r;
        r.status = "recognize";
        if (!recognizer.recognizeCharacters(r.characters,r.results,r.scores)) return r;
        // A local threshold can recover thin strokes lost to uneven green illumination.
        // Only replace a glyph if the alternative has a clearly stronger score.
        if (greenPlate && !fixed) {
            Mat gray, local;
            cvtColor(r.cropped,gray,COLOR_BGR2GRAY);
            int radius=max(5,gray.rows/4);
            adaptiveThreshold(gray,local,255,ADAPTIVE_THRESH_GAUSSIAN_C,
                              THRESH_BINARY_INV,2*radius+1,12);
            vector<Mat> alternate;
            vector<wstring> labels;
            vector<double> strength;
            if (segmenter.segmentCharacters(local,alternate,8) &&
                recognizer.recognizeCharacters(alternate,labels,strength)) {
                for (size_t i=0;i<strength.size();++i) {
                    if (strength[i]>r.scores[i]+.055) {
                        r.characters[i]=alternate[i];
                        r.results[i]=labels[i];
                        r.scores[i]=strength[i];
                    }
                }
            }
        }
        r.status = find(r.results.begin(),r.results.end(),L"?")==r.results.end() ? "ok" : "unknown";
    } catch (const cv::Exception&) { r.status += "_error"; }
    return r;
}
