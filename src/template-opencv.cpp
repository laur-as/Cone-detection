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

// create class to extract cone detection functionality
class ConeDetector {
public:
        std::vector<ConePosition> detectCones(const cv::Mat& image, const cv::Scalar& lowRange, 
                                         const cv::Scalar& highRange) const {
        cv::Mat hsv, mask;
        cv::cvtColor(image, hsv, cv::COLOR_BGR2HSV);
        cv::inRange(hsv, lowRange, highRange, mask);
        
        // Morphological operations for noise reduction
        cv::Mat kernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
        cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, kernel, cv::Point(-1, -1), 2);
        cv::morphologyEx(mask, mask, cv::MORPH_OPEN, kernel);
        
        // Find and filter contours
        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
        
        return filterContours(contours);
    }

private:
    std::vector<ConePosition> filterContours(const std::vector<std::vector<cv::Point>>& contours) const {
        std::vector<ConePosition> validCones;
        
        for (const auto& contour : contours) {
            if (!isValidCone(contour)) continue;
            
            cv::Rect boundingBox = cv::boundingRect(contour);
            ConePosition cone;
            cone.x = boundingBox.x + boundingBox.width / 2;
            cone.y = boundingBox.y + boundingBox.height / 2;
            cone.boundingBox = boundingBox;
            
            validCones.push_back(cone);
        }
        
        return validCones;
    }
    
    bool isValidCone(const std::vector<cv::Point>& contour) const {
        double area = cv::contourArea(contour);
        if (area < Config::MIN_CONTOUR_AREA || area > Config::MAX_CONTOUR_AREA) return false;
        
        cv::Rect rect = cv::boundingRect(contour);
        double aspectRatio = static_cast<double>(rect.width) / rect.height;
        if (aspectRatio < Config::MIN_ASPECT_RATIO || aspectRatio > Config::MAX_ASPECT_RATIO) return false;
        
        double extent = area / (rect.width * rect.height);
        if (extent < Config::MIN_EXTENT) return false;
        
        double perimeter = cv::arcLength(contour, true);
        double circularity = (4 * M_PI * area) / (perimeter * perimeter);
        if (circularity < Config::MIN_CIRCULARITY) return false;
        
        return true;
    }
};


// create class to extract functionality for calculating steering
class SteeringCalculator {
public:
    double calculateSteering(const std::vector<ConePosition>& blueCones,
                           const std::vector<ConePosition>& yellowCones,
                           double angularVelocity, int imageWidth) const {
        double sensorSteering = calculateSensorBasedSteering(angularVelocity);
        double visionSteering = calculateVisionBasedSteering(blueCones, yellowCones, imageWidth);
        
        return fuseSteering(sensorSteering, visionSteering, angularVelocity);
    }

private:
    double calculateSensorBasedSteering(double angularVelocity) const {
        return angularVelocity * Config::ANGULAR_SCALING;
    }
    
    double calculateVisionBasedSteering(const std::vector<ConePosition>& blueCones,
                                      const std::vector<ConePosition>& yellowCones,
                                      int imageWidth) const {
        if (blueCones.empty() || yellowCones.empty()) return 0.0;
        
        double avgBlueX = calculateAverageX(blueCones);
        double avgYellowX = calculateAverageX(yellowCones);
        
        double laneCenterX = (avgBlueX + avgYellowX) / 2.0;
        double imageCenterX = static_cast<double>(imageWidth) / 2.0;
        double error = laneCenterX - imageCenterX;
        double normalizedError = error / imageCenterX;
        
        return Config::VISION_GAIN * normalizedError;
    }
    
    double calculateAverageX(const std::vector<ConePosition>& cones) const {
        if (cones.empty()) return 0.0;
        
        double sum = std::accumulate(cones.begin(), cones.end(), 0.0,
                                   [](double acc, const ConePosition& cone) {
                                       return acc + cone.x;
                                   });
        return sum / cones.size();
    }
    
    double fuseSteering(double sensorSteering, double visionSteering, double angularVelocity) const {
        double result;
        
        if (std::abs(angularVelocity) > Config::ANGULAR_THRESHOLD) {
            // Prioritize sensor data when significant angular velocity is detected
            if (std::abs(visionSteering) > 0.01) {
                result = Config::SENSOR_WEIGHT * sensorSteering + Config::VISION_WEIGHT * visionSteering;
            } else {
                result = sensorSteering;
            }
        } else {
            // Fall back to vision-based steering
            result = visionSteering;
        }
        
        // Apply steering limits
        if (result > Config::MAX_STEERING) {
            result = Config::MAX_STEERING;
        } else if (result < Config::MIN_STEERING) {
            result = Config::MIN_STEERING;
        }
        
        return result;
    }
};

// introduce a frame delay system. Main idea behind it is we need to tackle jitter from sudden reactions based on input frames.
// This way we simulate the way the car drives in the videos by tring to improve the stability of our calculations, i.e. a smooth steering adjustment by averaging out the noise from a couple of frames
// a lot of improvment was detected when this was introduced in video 145641
class FrameDelayManager {
private:
    std::queue<double> steeringQueue;
    std::queue<std::time_t> timestampQueue;
    int queueCounter = 0;

public:
    bool shouldDelay(bool isForward, int frameCounter) const {
        return isForward && frameCounter > 1;
    }
    
    void addFrame(double steering, std::time_t timestamp) {
        steeringQueue.push(steering);
        timestampQueue.push(timestamp);
        
        if (queueCounter < Config::QUEUE_SIZE) {
            queueCounter++;
        }
    }
    
    bool hasDelayedFrame() const {
        return queueCounter >= Config::QUEUE_SIZE && !steeringQueue.empty();
    }
    
    std::pair<double, std::time_t> getDelayedFrame() {
        auto result = std::make_pair(steeringQueue.front(), timestampQueue.front());
        steeringQueue.pop();
        timestampQueue.pop();
        return result;
    }
};

// intoduce a class for basic utility printing of our info and our success percentage to the console
class OutputManager {
private:
std::ofstream csvFile;

public:
    void initializeCSV(const std::string& filename) {
        csvFile.open(filename);
        csvFile << "timestamp,groundSteering,predictedSteering\n";
    }
    
    void writeCSVOutput(std::time_t timestamp, double groundSteering, double predictedSteering) {
        if (csvFile.is_open()) {
            csvFile << timestamp << "," << groundSteering << "," << predictedSteering << "\n";
        }
        // Keep the existing console output for debugging
        std::cout << "group_01;" << timestamp << ";" << predictedSteering << std::endl;
    }
    
    void closeCSV() {
        if (csvFile.is_open()) {
            csvFile.close();
        }
    
    void printAccuracyMetrics(const AccuracyMetrics& metrics) {
        std::cout << metrics.correctFrames << "::" << metrics.totalFrames << std::endl;
        std::cout << "Correctness (% frames within ±" << Config::ACCURACY_THRESHOLD 
                  << " steering error): " << std::fixed << std::setprecision(2) 
                  << metrics.getPercentage() << "%" << std::endl;
    }
};


// refactor rest of functionality into ImageProcessor, also has some utility stored inside
class ImageProcessor {
private:
    ConeDetector coneDetector;
    SteeringCalculator steeringCalculator;
    
public:
    struct ProcessingResult {
        std::vector<ConePosition> blueCones{};
        std::vector<ConePosition> yellowCones{};
        double predictedSteering = 0.0;
    };
    
    ProcessingResult processFrame(const cv::Mat& image, double angularVelocity) {
        ProcessingResult result;
        
        // Create ROI
        cv::Rect roi(0, Config::ROI_TOP_OFFSET, image.cols, image.rows - Config::ROI_TOP_OFFSET);
        cv::Mat imageROI = image(roi);
        
        // Detect cones
        result.blueCones = coneDetector.detectCones(imageROI, Config::BLUE_LOW, Config::BLUE_HIGH);
        result.yellowCones = coneDetector.detectCones(imageROI, Config::YELLOW_LOW, Config::YELLOW_HIGH);
        
        // Calculate steering
        result.predictedSteering = steeringCalculator.calculateSteering(
            result.blueCones, result.yellowCones, angularVelocity, imageROI.cols);
        
        return result;
    }
    
    void drawDetections(cv::Mat& image, const std::vector<ConePosition>& blueCones,
                       const std::vector<ConePosition>& yellowCones) {
        // Draw blue cones
        for (const auto& cone : blueCones) {
            cv::Rect adjustedRect = cone.boundingBox;
            adjustedRect.y += Config::ROI_TOP_OFFSET;
            cv::rectangle(image, adjustedRect, cv::Scalar(255, 0, 0), 2);
        }
        
        // Draw yellow cones
        for (const auto& cone : yellowCones) {
            cv::Rect adjustedRect = cone.boundingBox;
            adjustedRect.y += Config::ROI_TOP_OFFSET;
            cv::rectangle(image, adjustedRect, cv::Scalar(0, 255, 255), 2);
        }
    }
};


class MainSystem {
private:
    // add classes and sharedMemory space and OD4 Session so they are accessible here
    std::unique_ptr<cluon::SharedMemory> sharedMemory;
    cluon::OD4Session od4Session;
    SensorData sensorData;
    ImageProcessor imageProcessor;
    FrameDelayManager delayManager;
    OutputManager outputManager;
    AccuracyMetrics accuracyMetrics;
    
    // add state variables for queue of time stamps and determening direction of video/car
    std::time_t previousTimeStamp = 0;
    bool isForward = true;
    int frameCounter = 0;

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

    FrameData captureFrame(uint32_t width, uint32_t height) {
        FrameData frameData;
        
        sharedMemory->wait();
        sharedMemory->lock();
        {
            cv::Mat wrapped(height, width, CV_8UC4, sharedMemory->data());
            frameData.image = wrapped.clone();
            
            auto timeStamp = sharedMemory->getTimeStamp();
            if (timeStamp.first) {
                auto currentTimeStamp = cluon::time::toMicroseconds(timeStamp.second);
                if (currentTimeStamp != previousTimeStamp) {
                    frameData.timestamp = currentTimeStamp;
                    frameData.isValid = true;
                }
            }
        }
        sharedMemory->unlock();
        
        return frameData;
    }
    
    void updateDirectionState(std::time_t currentTimeStamp) {
        if (frameCounter < 1) {
            frameCounter++;
            previousTimeStamp = currentTimeStamp;
        } else if (frameCounter == 1) {
            isForward = (previousTimeStamp < currentTimeStamp);
            frameCounter++;
        }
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

     void handleOutput(const FrameData& frameData, const ImageProcessor::ProcessingResult& result, double groundSteering) {
        accuracyMetrics.update(result.predictedSteering, groundSteering);
        
        if (delayManager.shouldDelay(isForward, frameCounter)) {
            delayManager.addFrame(groundSteering, frameData.timestamp);
            
            if (delayManager.hasDelayedFrame()) {
                std::pair<double, std::time_t> delayedData = delayManager.getDelayedFrame();
                outputManager.writeOutput(delayedData.second, delayedData.first, result.predictedSteering);
            }
        } else {
            outputManager.writeOutput(frameData.timestamp, groundSteering, result.predictedSteering);
        }
    }
    
    void displayDebugInfo(cv::Mat& image, const ImageProcessor::ProcessingResult& result) {
        imageProcessor.drawDetections(image, result.blueCones, result.yellowCones);
        
        cv::Rect roi(0, Config::ROI_TOP_OFFSET, image.cols, image.rows - Config::ROI_TOP_OFFSET);
        cv::Mat imageROI = image(roi);
        
        cv::imshow(sharedMemory->name().c_str(), image);
        cv::imshow("ROI", imageROI);
        cv::waitKey(1);
    }


public:
    MainSystem(const std::string& sharedMemoryName, uint16_t cid)
        : sharedMemory(std::make_unique<cluon::SharedMemory>(sharedMemoryName)),
          od4Session(cid) {
        setupMessageHandlers();
         if (!outputFile.empty()) {
        outputManager.initializeCSV(outputFile);
    }
}

// Update handleOutput method
void handleOutput(const FrameData& frameData, const ImageProcessor::ProcessingResult& result, double groundSteering) {
    accuracyMetrics.update(result.predictedSteering, groundSteering);
    
    if (delayManager.shouldDelay(isForward, frameCounter)) {
        delayManager.addFrame(groundSteering, frameData.timestamp);
        
        if (delayManager.hasDelayedFrame()) {
            auto delayedData = delayManager.getDelayedFrame();
            outputManager.writeOutput(delayedData.second, delayedData.first, result.predictedSteering);
            outputManager.writeCSVOutput(delayedData.second, delayedData.first, result.predictedSteering);
        }
    } else {
        outputManager.writeOutput(frameData.timestamp, groundSteering, result.predictedSteering);
        outputManager.writeCSVOutput(frameData.timestamp, groundSteering, result.predictedSteering);
    }
    }
    
    bool initialize() {
        return sharedMemory && sharedMemory->valid();
    }
    
    void run(uint32_t width, uint32_t height, bool verbose) {
        while (od4Session.isRunning()) {
            auto frameData = captureFrame(width, height);
            if (!frameData.isValid) continue;
            
            updateDirectionState(frameData.timestamp);
            
            double groundSteering, angularVelocity;
            getSensorData(groundSteering, angularVelocity);
            
            auto processingResult = imageProcessor.processFrame(frameData.image, angularVelocity);
            
            if (verbose) {
                displayDebugInfo(frameData.image, processingResult);
            }
            
            handleOutput(frameData, processingResult, groundSteering);
            
            previousTimeStamp = frameData.timestamp;
        }
        
        outputManager.printAccuracyMetrics(accuracyMetrics);
    }
    
};


int32_t main(int32_t argc, char **argv) {

    // Parse the command line parameters as we require the user to specify some mandatory information on startup.
    auto commandlineArguments = cluon::getCommandlineArguments(argc, argv);
    if (commandlineArguments.count("cid") == 0 ||
        commandlineArguments.count("name") == 0 ||
        commandlineArguments.count("width") == 0 ||
        commandlineArguments.count("height") == 0) {
        
        std::cerr << argv[0] << " attaches to a shared memory area containing an ARGB image." << std::endl;
        std::cerr << "Usage:   " << argv[0] << " --cid=<OD4 session> --name=<name of shared memory area> --width=<width> --height=<height> [--verbose]" << std::endl;
        std::cerr << "Example: " << argv[0] << " --cid=253 --name=img --width=640 --height=480 --verbose" << std::endl;
        return 1;
    }
    
    // Extract the values from the command line parameters
    const std::string name = commandlineArguments["name"];
    const uint32_t width = static_cast<uint32_t>(std::stoi(commandlineArguments["width"]));
    const uint32_t height = static_cast<uint32_t>(std::stoi(commandlineArguments["height"]));
    const uint16_t cid = static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]));
    const bool verbose = commandlineArguments.count("verbose") != 0;
   
   // initalize the system 
   MainSystem system(name, cid, outputFile);
    
    if (!system.initialize()) {
        std::cerr << argv[0] << ": Shared memory not valid" << std::endl;
        return 1;
    }
    
    std::clog << argv[0] << ": Successfully initialized system" << std::endl;
    system.run(width, height, verbose);

    return 0;
}
