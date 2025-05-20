#ifndef STEERINGCONTROLLER_HPP
#define STEERINGCONTROLLER_HPP

#include <string>
#include <memory>
#include <cstdint>
#include "cluon-complete.hpp"
#include "SensorHandler.hpp"
#include "ImageProcessor.hpp"
#include "DirectionDetector.hpp"

class SteeringController {
public:
    SteeringController(cluon::OD4Session& od4, const std::string& memoryName, uint32_t width, uint32_t height, bool verbose);

    void run();
    void processFrame();
    void setupOD4Triggers();

private:
    cluon::OD4Session& m_od4;
    std::unique_ptr<cluon::SharedMemory> m_sharedMemory;
    uint32_t m_width;
    uint32_t m_height;
    bool m_verbose;
    SensorHandler m_sensorHandler;
    ImageProcessor m_imageProcessor;
    DirectionDetector m_directionDetector;

    double m_currentSteering;
};

#endif
