#ifndef STEERINGWHEELCALCULATOR_HPP
#define STEERINGWHEELCALCULATOR_HPP
#include <opencv2/core.hpp>
#include <string>
#include "DirectionDetector.hpp"

/**
 * @brief Class to calculate steering wheel angle based on cone detection and infrared readings
 */
class SteeringWheelCalculator {
private:
    DirectionDetector m_directionDetector;
    double m_steering;
    double m_incrementSteering;
    
public:
    /**
     * @brief Constructor
     * @param incrementSteering The steering increment value (default 0.045)
     */
    SteeringWheelCalculator(double incrementSteering = 0.045) :
        m_steering(0.0),
        m_incrementSteering(incrementSteering) {
    }
    
    /**
     * @brief Calculate steering based on IR sensors and cone counts
     * @param rightIR Right infrared sensor reading
     * @param leftIR Left infrared sensor reading
     * @param rightCones Number of cones detected on the right
     * @param leftCones Number of cones detected on the left
     * @return Calculated steering value
     */
    double calculateSteering(double rightIR, double leftIR, int rightCones, int leftCones) {
        // Reset steering to 0
        m_steering = 0.0;
        
        // Adjust steering based on IR sensors
        if (rightIR <= 0.007) {
            m_steering = m_steering + m_incrementSteering;
        }
        if (leftIR <= 0.007) {
            m_steering = m_steering - m_incrementSteering;
        }
        
        // Adjust steering based on cone counts
        if (rightCones == 0) {
            m_steering = -0.15;
        }
        if (leftCones == 0) {
            m_steering = 0.15;
        }
        
        return m_steering;
    }
    
    /**
     * @brief Update steering based on cone positions (for direction detection) 
     *        and sensors/cone counts (for steering calculation)
     * @param blueRect Rectangle representing the blue cone
     * @param yellowRect Rectangle representing the yellow cone
     * @param rightIR Right infrared sensor reading
     * @param leftIR Left infrared sensor reading
     * @param blueCones Number of blue cones detected
     * @param yellowCones Number of yellow cones detected
     * @return Calculated steering value
     */
    double updateSteering(const cv::Rect& blueRect, const cv::Rect& yellowRect, 
                         double rightIR, double leftIR, int blueCones, int yellowCones) {
        // Update direction detection
        m_directionDetector.updateDirection(blueRect, yellowRect);
        
        // Calculate steering based on direction
        if (m_directionDetector.isDirectionEstablished()) {
            if (m_directionDetector.getTrackDirection() == "Clockwise") {
                // For clockwise: yellow cones on right, blue cones on left
                m_steering = calculateSteering(rightIR, leftIR, yellowCones, blueCones);
            } else if (m_directionDetector.getTrackDirection() == "Counter-Clockwise") {
                // For counter-clockwise: blue cones on right, yellow cones on left
                m_steering = calculateSteering(rightIR, leftIR, blueCones, yellowCones);
            }
        }
        
        return m_steering;
    }
    
    /**
     * @brief Get the current steering value
     * @return Current steering value
     */
    double getSteering() const {
        return m_steering;
    }
    
    /**
     * @brief Get the direction detector reference
     * @return Reference to the DirectionDetector
     */
    const DirectionDetector& getDirectionDetector() const {
        return m_directionDetector;
    }
    
    /**
     * @brief Set the steering increment value
     * @param incrementSteering New steering increment value
     */
    void setIncrementSteering(double incrementSteering) {
        m_incrementSteering = incrementSteering;
    }
};
#endif // STEERINGWHEELCALCULATOR_HPP