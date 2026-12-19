#include "armor_extend.hpp"

std::vector<std::vector<cv::Point2i>> Detect(const cv::Mat& bgr)
{   if (bgr.empty()) return {};
    cv::Mat imgMask;
    DetectResult result = runDetect(bgr, 2, imgMask);

    std::vector<std::vector<cv::Point2i>> Armors;

    for (int i = 0; i < result.temarmor.size(); i++){
        std::vector<cv::Point2f> corners = ordercorners(result.temarmor[i]);
        std::vector<cv::Point2i> truearmorconners;
        for (int j = 0; j < corners.size(); j++) {
            truearmorconners.emplace_back(cvRound(corners[j].x),
                             cvRound(corners[j].y));
        }
        Armors.push_back(truearmorconners);
    }

    return Armors;
}
