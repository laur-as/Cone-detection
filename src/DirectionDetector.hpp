#ifndef DIRECTIONDETECTOR_HPP
#define DIRECTIONDETECTOR_HPP

#include <opencv2/core.hpp>
#include <string>

/**
 * @brief Class to detect and track the driving direction (clockwise/counter-clockwise)
 */
class DirectionDetector {
private:
    std::string m_trackDirection;
    int m_clockwiseCount;
    int m_counterClockwiseCount;
    int m_directionSamplesCollected;
    static const int REQUIRED_SAMPLES = 10;

public:
    DirectionDetector() :
        m_trackDirection("Unknown"),
        m_clockwiseCount(0),
        m_counterClockwiseCount(0),
        m_directionSamplesCollected(0) {
    }

    void updateDirection(const cv::Rect& blueRect, const cv::Rect& yellowRect) {
        if (m_directionSamplesCollected < REQUIRED_SAMPLES && 
            blueRect.x != 0 && yellowRect.x != 0) {
            
            if (blueRect.x < yellowRect.x) {
                m_clockwiseCount++;
            } else if (blueRect.x > yellowRect.x) {
                m_counterClockwiseCount++;
            }

            if (m_clockwiseCount > m_counterClockwiseCount) {
                m_trackDirection = "Clockwise";
            } else if (m_counterClockwiseCount > m_clockwiseCount) {
                m_trackDirection = "Counter-Clockwise";
            }

            m_directionSamplesCollected++;
        }
    }

    const std::string& getTrackDirection() const {
        return m_trackDirection;
    }

    bool isDirectionEstablished() const {
        return m_directionSamplesCollected >= REQUIRED_SAMPLES;
    }
};

#endif // DIRECTIONDETECTOR_HPP