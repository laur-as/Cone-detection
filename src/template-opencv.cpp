/*
 * Copyright (C) 2020  Christian Berger
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "cluon-complete.hpp"
#include "opendlv-standard-message-set.hpp"

#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>


#include <chrono>
#include <mutex>
#include <numeric>
#include <iomanip>  // for std::setprecision
#include <cmath>  // import math library for mathematical operations
#include <queue>
#include <fstream>
#include <memory>
#include <algorithm>

// Idea to use namespaces to store all the different variables easily: https://learn.microsoft.com/en-us/cpp/cpp/namespaces-cpp?view=msvc-170

namespace Config {
    // define the maximum and minimum value that the steering value can be
    // therefore if the calculation is over this limit we can cap out and be quite sure that a higher/lower value would not be correct
    constexpr double MAX_STEERING = 0.25;
    constexpr double MIN_STEERING = -0.25;

    // region of the top of the image that does not interest us. reduce noise and computation load in this way
    constexpr int ROI_TOP_OFFSET = 230;

    // size of queue for storing frames
    constexpr int QUEUE_SIZE = 2;

    // the accuracy needed for a prediction to be valid
    constexpr double ACCURACY_THRESHOLD = 0.09;


    // Move HSV Ranges to global variables
// Tone down saturation of blueHigh and yellowHigh based on manual experimentation from A14
cv::Scalar BLUE_LOW = cv::Scalar(80, 125, 40);
cv::Scalar BLUE_HIGH = cv::Scalar(135, 255, 180);
cv::Scalar YELLOW_LOW = cv::Scalar(15, 40, 80);
cv::Scalar YELLOW_HIGH = cv::Scalar(40, 180, 255);

    // Move all contour filtering parameters 
    constexpr double MIN_CONTOUR_AREA = 100.0;
    constexpr double MAX_CONTOUR_AREA = 8000.0;
    constexpr double MIN_ASPECT_RATIO = 0.2;
    constexpr double MAX_ASPECT_RATIO = 2.0;
    constexpr double MIN_EXTENT = 0.3;
    constexpr double MIN_CIRCULARITY = 0.3;

     // Steering calculation parameters
    constexpr double ANGULAR_SCALING = 0.3 / 86.0;
    constexpr double VISION_GAIN = 0.15;
    constexpr double ANGULAR_THRESHOLD = 5.0;
    constexpr double SENSOR_WEIGHT = 0.8;
    constexpr double VISION_WEIGHT = 0.2;

}

// data structure to represent a singular cone object
struct ConePosition {
    int x = 0;
    int y = 0;
    cv::Rect boundingBox{};
};

// data structure to represent the data from sensors
struct SensorData {
    double groundSteering = 0.0;
    double angularVelocity = 0.0;

    // synchronize the access to the sensor values so that the values are safe to read and write from multiple threads
    mutable std::mutex groundSteeringMutex;
    mutable std::mutex angularVelocityMutex;
    
    // copy and assignment is deleted, so therefore I can safely move an object of this type bu I cant copy it. This is useful so we can use it in the vectors
    SensorData() = default;
    SensorData(const SensorData&) = delete;
    SensorData& operator=(const SensorData&) = delete;
    SensorData(SensorData&&) = default;
    SensorData& operator=(SensorData&&) = default;
};

// data structure to represent a singular frame
struct FrameData {
    cv::Mat image{};
    std::time_t timestamp = 0;
    bool isValid = false;
};

// data structure to represent utils for measuring accuracy of our approach
struct AccuracyMetrics {
    int correctFrames = 0;
    int totalFrames = 0;
    
    void update(double predicted, double actual) {
        if (std::fabs(actual) > 1e-9) {  // Use epsilon based on this stackoverflow thread to tackle warning when comparing double to 0: https://stackoverflow.com/questions/19837576/comparing-floating-point-number-to-zero
            totalFrames++;
            if (std::fabs(actual - predicted) < Config::ACCURACY_THRESHOLD) {
                correctFrames++;
            }
        }
    }
    
    double getPercentage() const {
        return totalFrames > 0 ? (static_cast<double>(correctFrames) / totalFrames) * 100.0 : 0.0;
    }
};


class LaneDetectionSystem {
private:
    void setupMessageHandlers() {
        // Ground steering request handler
        auto onGroundSteeringRequest = [this](cluon::data::Envelope &&env) {
            std::lock_guard<std::mutex> lock(sensorData.groundSteeringMutex);
            auto gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
            sensorData.groundSteering = gsr.groundSteering();
        };
        od4Session.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(), onGroundSteeringRequest);
        
        // Angular velocity handler
        auto onAngularVelocityReading = [this](cluon::data::Envelope &&env) {
            std::lock_guard<std::mutex> lock(sensorData.angularVelocityMutex);
            auto avr = cluon::extractMessage<opendlv::proxy::AngularVelocityReading>(std::move(env));
            sensorData.angularVelocity = avr.angularVelocityZ();
        };
        od4Session.dataTrigger(opendlv::proxy::AngularVelocityReading::ID(), onAngularVelocityReading);
    }
    
    void getSensorData(double& groundSteering, double& angularVelocity) {
        {
            std::lock_guard<std::mutex> lock(sensorData.groundSteeringMutex);
            groundSteering = sensorData.groundSteering;
        }
        {
            std::lock_guard<std::mutex> lock(sensorData.angularVelocityMutex);
            angularVelocity = sensorData.angularVelocity;
        }
    }
};

int32_t main(int32_t argc, char **argv) {
    auto commandlineArguments = cluon::getCommandlineArguments(argc, argv);
    
    // Validate command line arguments
    if (commandlineArguments.count("cid") == 0 ||
        commandlineArguments.count("name") == 0 ||
        commandlineArguments.count("width") == 0 ||
        commandlineArguments.count("height") == 0) {
        
        std::cerr << argv[0] << " attaches to a shared memory area containing an ARGB image." << std::endl;
        std::cerr << "Usage:   " << argv[0] << " --cid=<OD4 session> --name=<name of shared memory area> --width=<width> --height=<height> [--verbose]" << std::endl;
        std::cerr << "Example: " << argv[0] << " --cid=253 --name=img --width=640 --height=480 --verbose" << std::endl;
        return 1;
    }
    
    // Parse arguments
    const std::string name = commandlineArguments["name"];
    const uint32_t width = static_cast<uint32_t>(std::stoi(commandlineArguments["width"]));
    const uint32_t height = static_cast<uint32_t>(std::stoi(commandlineArguments["height"]));
    const uint16_t cid = static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]));
    const bool verbose = commandlineArguments.count("verbose") != 0;
    
   /*
    
    if (!system.initialize()) {
        std::cerr << argv[0] << ": Shared memory not valid" << std::endl;
        return 1;
    }
    
    std::clog << argv[0] << ": Successfully initialized lane detection system" << std::endl;
    system.run(width, height, verbose);
    
    */

    return 0;
}
