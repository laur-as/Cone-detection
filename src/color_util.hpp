#ifndef COLOR_UTILS_HPP
#define COLOR_UTILS_HPP

#include <opencv2/core.hpp>
#include <string>

cv::Mat maskColor(const cv::Mat& hsv, const std::string& color);

#endif 
