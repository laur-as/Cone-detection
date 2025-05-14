#include "color_utils.hpp"
#include <opencv2/imgproc.hpp>  
#include <opencv2/core.hpp>

cv::Mat maskColor(const cv::Mat& hsv, const std::string& color) {
    cv::Mat mask;

    if (color == "blue") {
        cv::inRange(hsv, cv::Scalar(90, 100, 100), cv::Scalar(130, 255, 255), mask);
    } else if (color == "yellow") {
        cv::inRange(hsv, cv::Scalar(20, 100, 100), cv::Scalar(30, 255, 255), mask);
    }

    return mask;
}
