#ifndef CHARACTER_SEGMENTATION_H
#define CHARACTER_SEGMENTATION_H

#include "Common.h"

class CharacterSegmenter {
public:
    bool segmentCharacters(const Mat& binary, vector<Mat>& characters,
                           int count, bool fixed = false);
};
#endif
