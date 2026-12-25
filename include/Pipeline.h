#pragma once
#include "PlateDetection.h"
#include "PlatePreprocess.h"
#include "CharacterSegmentation.h"
#include "CharacterRecognition.h"
#include <filesystem>

Mat readImage(const std::filesystem::path& file, int mode);

struct Recognition {
    Mat original, display, corrected, cropped, binary;
    vector<Mat> characters;
    vector<wstring> results;
    vector<double> scores;
    Rect box;
    string status = "read";
    int slots = 0;
};

class Pipeline {
    PlateDetector detector;
    PlatePreprocessor preprocessor;
    CharacterSegmenter segmenter;
    CharacterRecognizer recognizer;
public:
    bool load();
    Recognition run(const std::filesystem::path& path, bool fixed = false, int lastStep = 6);
};
