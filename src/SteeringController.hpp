#ifndef STEERINGCONTROLLER_HPP
#define STEERINGCONTROLLER_HPP

#include <memory>
#include <string>
#include "cluon-complete.hpp"
#include <opencv2/core.hpp>
#include "DirectionDetector.hpp"
#include "SensorHandler.hpp"
#include "ImageProcessor.hpp"
#

class SteeringController {
private:
    cluon::OD4Session& m_od4;
    std::unique_ptr<cluon::SharedMemory> m_sharedMemory;
    uint32_t m_width;
    uint32_t m_height;
    bool m_verbose;
    
    DirectionDetector m_directionDetector;
    SensorHandler m_sensorHandler;
    ImageProcessor m_imageProcessor;
    SteeringCalculator m_steeringCalculator;
    
    void setupOD4Triggers();
    void processFrame();
    
public:
    SteeringController(cluon::OD4Session& od4, const std::string& memoryName, 
                      uint32_t width, uint32_t height, bool verbose);
    
    void run();
};

#endif // STEERINGCONTROLLER_HPP