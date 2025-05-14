#include "color_utils.hpp"

//convert video frames into color

cv:: Mat convertToHSV(const cv::Mat &frame) { 

    cv:: Mat hsv;
    cv:: cvtColor(frame, hsv, cv:: COLOR_BGR2HSV);
    cv:: imshow("HSV", hsv);

    return hsv;
}