#ifndef SENSORHANDLER_HPP
#define SENSORHANDLER_HPP

#include <mutex>

/**
* This class is responsible for storing and managing data from two IR sensors,
 */
class SensorHandler{
  private:
    double m_leftIRValue; //most recent left IR sensor value
    double m_rightIRValue; //most recent rightIR sensor value
    std::mutex m_sensorMutex; // Mutex to protect access to IR values

  public:
    SensorHandler():
    // initialize IR values to 0
        m_leftIRValue(0.0),
        m_rightIRValue(0.0){}
    // Update the value of the left IR sensor, using mutex to ensure only one thread access data sensor at a time
    void updateLeftIR(double value){
        std::lock_guard<std::mutex> lock(m_sensorMutex);
        m_leftIRValue=value;
    }
    // Update the value of the right IR sensor
    void updateRightIR(double value){
        std::lock_guard<std::mutex> lock(m_sensorMutex);
        m_rightIRValue=value;
    }
    // get the most recent value of left IR
    double getLeftIR() const{
        return m_leftIRValue;
    }
    // get the most recent value of the right IR
    double getRightIR() const{
        return m_rightIRValue;
    }

};

#endif