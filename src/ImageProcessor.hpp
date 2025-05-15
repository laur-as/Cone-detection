// ImageProcessor.hpp
#ifndef IMAGE_PROCESSOR_HPP
#define IMAGE_PROCESSOR_HPP

#include <opencv2/core/core.hpp>
#include <opencv2/imgproc.hpp>
#include <vector>
class ImageProcessor {
    private:
    cv::Mat m_originalImage;
    cv::Mat m_processedImage;
    cv::Mat m_hsvImage;
    cv::Mat m_yellowMask;
    cv::Mat m_blueMask;
    
    std::vector<std::vector<cv::Point>> m_yellowContours;
    std::vector<std::vector<cv::Point>> m_blueContours;
    
    cv::Rect m_largestYellowRect;
    cv::Rect m_largestBlueRect;
    
    int m_yellowConesCount;
    int m_blueConesCount;
    
    static const int MIN_CONTOUR_AREA = 80;
    static const int CONE_DETECTION_THRESHOLD = 120;

public:
    ImageProcessor() : 
        m_yellowConesCount(0),
        m_blueConesCount(0) {
    }
    
    void processImage(const cv::Mat& inputImage) {
        // Reset counters
        m_yellowConesCount = 0;
        m_blueConesCount = 0;
        
        // Copy input image
        inputImage.copyTo(m_originalImage);
        inputImage.copyTo(m_processedImage);
        
        // Apply region of interest masks
        applyROIMasks();
        
        // Convert to HSV and apply color thresholds
        applyColorThresholds();
        
        // Find contours and analyze them
        findAndAnalyzeContours();
    }
    
    void applyROIMasks() {
        // Draw box around unnecessary part of car (to avoid conflicts)
        cv::rectangle(m_processedImage, cv::Point(150, 385), cv::Point(500, 500), cv::Scalar(0, 0, 0), CV_FILLED);
        
        // Draw box in region above cones, to avoid conflicts with irrelevant objects
        cv::rectangle(m_processedImage, cv::Point(0, 0), cv::Point(650, 250), cv::Scalar(0, 0, 0), CV_FILLED);
    }
    

void applyColorThresholds() {
    // Convert to HSV color space
    cv::cvtColor(m_processedImage, m_hsvImage, cv::COLOR_BGR2HSV);
    
    // Create yellow color mask (combining two ranges for better detection)
    cv::Mat yellowMask1, yellowMask2;
    cv::inRange(m_hsvImage, cv::Scalar(12, 20, 20), cv::Scalar(70, 100, 250), yellowMask1);
    cv::inRange(m_hsvImage, cv::Scalar(8, 20, 20), cv::Scalar(11, 100, 250), yellowMask2);
    m_yellowMask = yellowMask1 | yellowMask2;
    
    // Create blue color mask with optimized thresholds
    cv::inRange(m_hsvImage, cv::Scalar(80, 125, 8), cv::Scalar(135, 255, 210), m_blueMask);
    
    // Apply morphological operations to reduce noise 
    int morphSize = 2;
    cv::Mat element = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(morphSize + 1, morphSize + 1));
    cv::morphologyEx(m_yellowMask, m_yellowMask, cv::MORPH_CLOSE, element);
    cv::morphologyEx(m_blueMask, m_blueMask, cv::MORPH_CLOSE, element);
}
    
    void findAndAnalyzeContours() {
        // Find contours for blue and yellow masks
        cv::findContours(m_blueMask, m_blueContours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
        cv::findContours(m_yellowMask, m_yellowContours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
        
        // Process yellow contours
        int largestAreaYellow = 0;
        for (const auto& contour : m_yellowContours) {
            cv::Rect boundRect = cv::boundingRect(contour);
            if (boundRect.area() > MIN_CONTOUR_AREA) {
                // Draw rectangle around detected yellow cone
                cv::rectangle(m_originalImage, boundRect.tl(), boundRect.br(), cv::Scalar(6, 82, 58), 3);
                
                // Track largest yellow object
                if (boundRect.area() > largestAreaYellow) {
                    largestAreaYellow = boundRect.area();
                    m_largestYellowRect = boundRect;
                }
                
                // Count if it's large enough to be a cone
                if (boundRect.area() > CONE_DETECTION_THRESHOLD) {
                    m_yellowConesCount++;
                }
            }
        }
        
        // Process blue contours
        int largestAreaBlue = 0;
        for (const auto& contour : m_blueContours) {
            cv::Rect boundRect = cv::boundingRect(contour);
            if (boundRect.area() > MIN_CONTOUR_AREA) {
                // Draw rectangle around detected blue cone
                cv::rectangle(m_originalImage, boundRect.tl(), boundRect.br(), cv::Scalar(0, 255, 0), 3);
                
                // Track largest blue object
                if (boundRect.area() > largestAreaBlue) {
                    largestAreaBlue = boundRect.area();
                    m_largestBlueRect = boundRect;
                }
                
                // Count if it's large enough to be a cone
                if (boundRect.area() > CONE_DETECTION_THRESHOLD) {
                    m_blueConesCount++;
                }
            }
        }
    }
    
    const cv::Mat& getProcessedImage() const {
        return m_originalImage;
    }
    
    int getYellowConesCount() const {
        return m_yellowConesCount;
    }
    
    int getBlueConesCount() const {
        return m_blueConesCount;
    }
    
    const cv::Rect& getLargestYellowRect() const {
        return m_largestYellowRect;
    }
    
    const cv::Rect& getLargestBlueRect() const {
        return m_largestBlueRect;
    }
    };

#endif // IMAGE_PROCESSOR_HP