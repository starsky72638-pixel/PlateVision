#include "CharacterSegmentation.h"

bool segmentFixed(const Mat& binary, vector<Mat>& characters) {
    characters.clear();
    if (binary.cols < 64 || binary.rows < 8) return false;

    int w = binary.cols;
    int h = binary.rows;

    // 圆点位置：固定比例法（中国蓝牌圆点中心距左边缘 ≈ 0.30w）
    const double DOT_RATIO = 0.30;
    int dotX = (int)(w * DOT_RATIO);

    // 圆点半径估算
    int dotRadius = max(3, h / 18);
    int gap = dotRadius / 2;

    // 左右分区
    int leftStart = 0;
    int leftEnd = dotX - dotRadius - gap;
    int rightStart = dotX + dotRadius + gap;
    int rightEnd = w;

    // 边界保护
    leftEnd = max(leftStart + 20, min(leftEnd, w * 4 / 10));
    rightStart = min(rightEnd - 20, max(rightStart, w * 3 / 10));

    int leftWidth = leftEnd - leftStart;
    int rightWidth = rightEnd - rightStart;

    // 左半区2等分，右半区5等分
    int charW_L = leftWidth / 2;
    int charW_R = rightWidth / 5;

    // 每等分向内缩 margin，减少边缘粘连
    int shrinkL = max(1, charW_L / 10);
    int shrinkR = max(1, charW_R / 10);

    // 逐个提取字符
    Rect charRects[7];
    charRects[0] = Rect(leftStart + shrinkL, 0, charW_L - shrinkL * 2, h);          // 省简称
    charRects[1] = Rect(leftStart + charW_L + shrinkL, 0, charW_L - shrinkL * 2, h); // 字母
    for (int i = 0; i < 5; i++) {
        int cx = rightStart + i * charW_R;
        charRects[2 + i] = Rect(cx + shrinkR, 0, charW_R - shrinkR * 2, h);
    }

    for (int i = 0; i < 7; i++) {
        Rect r = charRects[i] & Rect(0, 0, w, h);
        if (r.area() <= 0) {
            characters.clear();
            return false;
        }
        characters.push_back(binary(r).clone());
    }

    return true;
}

// Keep the plate layout as a prior. Move each boundary toward a local
// projection minimum, with a displacement penalty to protect narrow glyphs.
bool CharacterSegmenter::segmentCharacters(const Mat& binary, vector<Mat>& out,
                                           int count, bool fixed) {
    out.clear();
    if (binary.type()!=CV_8UC1 || binary.rows<8 || binary.cols<64) return false;
    if (fixed) return segmentFixed(binary,out);
    if (count!=7 && count!=8) return false;
    const int w=binary.cols, h=binary.rows, pad=h/10;
    Mat projection;
    reduce(binary.rowRange(pad,h-pad),projection,0,REDUCE_AVG,CV_32F);
    // Prefer complete character components when all slots are present.
    Mat labels,stats,centres;
    int n=connectedComponentsWithStats(binary,labels,stats,centres);
    vector<Rect> glyphs;
    for(int id=1;id<n;++id) {
        auto v=stats.ptr<int>(id);
        if(v[3]<.46*h || v[3]>.97*h || v[2]>.17*w || v[2]<.012*w) continue;
        glyphs.emplace_back(v[0],v[1],v[2],v[3]);
    }
    sort(glyphs.begin(),glyphs.end(),[](Rect a,Rect b){return a.x<b.x;});
    if(glyphs.size()==count && glyphs.back().x-glyphs.front().x>.68*w) {
        for(auto box:glyphs) out.push_back(binary(box).clone());
        return true;
    }
    const double pitch=w/(count+.45);
    auto valley=[&](double x) {
        int best=cvRound(x);
        double cost=1e9;
        for(int j=cvRound(x-.24*pitch);j<=cvRound(x+.24*pitch);++j) {
            double value=projection.at<float>(0,j)+100*abs(j-x)/pitch;
            if(value<cost){cost=value;best=j;}
        }
        return best;
    };
    int start=0;
    for(int i=0;i<count;++i) {
        if(i==2) start=valley(2.45*pitch);
        int end=i==count-1?w:valley((i+1+(i>=2?.45:0))*pitch);
        if(end<=start){out.clear();return false;}
        Mat slot=binary(Rect(start,pad,end-start,h-2*pad)).clone();
        // Remove isolated rivets and fragments from the outer plate frame.
        Mat ids, regions, centers;
        int components=connectedComponentsWithStats(slot,ids,regions,centers);
        for(int k=1;k<components;++k) {
            auto v=regions.ptr<int>(k);
            bool frame=(v[2]>.85*slot.cols && v[3]<.12*h);
            bool speck=v[4]<.012*slot.total();
            if(frame || speck) slot.setTo(0,ids==k);
        }
        out.push_back(slot);
        start=end;
    }
    return true;
}
