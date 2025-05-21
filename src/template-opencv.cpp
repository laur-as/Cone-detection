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


int32_t main(int32_t argc, char **argv) {
    int32_t retCode{1};

    auto commandlineArguments = cluon::getCommandlineArguments(argc, argv);
    if ((0 == commandlineArguments.count("cid")) ||
        (0 == commandlineArguments.count("name")) ||
        (0 == commandlineArguments.count("width")) ||
        (0 == commandlineArguments.count("height"))) {

        std::cerr << argv[0] << " attaches to a shared memory area containing an ARGB image." << std::endl;
        std::cerr << "Usage:   " << argv[0] << " --cid=<OD4 session> --name=<name of shared memory area> --width=<width> --height=<height> [--verbose]" << std::endl;
        std::cerr << "Example: " << argv[0] << " --cid=253 --name=img --width=640 --height=480 --verbose" << std::endl;
    }
    else {
        const std::string NAME{commandlineArguments["name"]};
        const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
        const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
        const bool VERBOSE{commandlineArguments.count("verbose") != 0};

        // Attach to shared memory 
        std::unique_ptr<cluon::SharedMemory> sharedMemory{new cluon::SharedMemory{NAME}};
        if (sharedMemory && sharedMemory->valid()) {
            std::clog << argv[0] << ": Attached to shared memory '" << sharedMemory->name()
                      << " (" << sharedMemory->size() << " bytes)." << std::endl;

            // Set up OD4 session to receive messages like GroundSteeringRequest
            cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]))};

            // Subscribe to GroundSteeringRequest
            opendlv::proxy::GroundSteeringRequest gsr;
            std::mutex gsrMutex;
            auto onGroundSteeringRequest = [&gsr, &gsrMutex](cluon::data::Envelope &&env) {
                std::lock_guard<std::mutex> lck(gsrMutex);
                gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
            };
            od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(), onGroundSteeringRequest);

            // Declaring variables to count average and framecount
            int countAVG = 0;
            int frameCount = 0;
            
            // Main processing loop
            while (od4.isRunning()) {
                cv::Mat img, hsv_img, blueConesMask, yellowConesMask;

                // Wait for new frame from shared memory and copy it
                sharedMemory->wait();
                sharedMemory->lock();
                {
                    cv::Mat wrapped(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
                   
                    img = wrapped.clone();  // Clone the image to avoid modifying the memory directly
                }
               int64_t sampleTimeMicro = cluon::time::toMicroseconds(sharedMemory->getTimeStamp().second);

                sharedMemory->unlock();

                // Convert image to HSV color space for better color segmentation
                cv::cvtColor(img, hsv_img, cv::COLOR_BGR2HSV);

                // Determine the threshold to be able to isolate blue and yellow cones
                cv::inRange(hsv_img, cv::Scalar(85, 50, 40), cv::Scalar(150, 255, 255), blueConesMask);
                cv::inRange(hsv_img, cv::Scalar(10, 50, 70), cv::Scalar(45, 255, 255), yellowConesMask);

                // Morphological closing to fill the gaps and smooth the mask
                cv::morphologyEx(blueConesMask, blueConesMask, cv::MORPH_CLOSE, cv::Mat(), cv::Point(-1, -1), 2);
                cv::morphologyEx(yellowConesMask, yellowConesMask, cv::MORPH_CLOSE, cv::Mat(), cv::Point(-1, -1), 2);

                // Find contours from mask
                std::vector<std::vector<cv::Point>> rawBlueConts, rawYellowConts;
                cv::findContours(blueConesMask, rawBlueConts, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
                cv::findContours(yellowConesMask, rawYellowConts, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

                // Filter contours based on shape/size properties
                auto filterContours = [](const std::vector<std::vector<cv::Point>>& inputContours) {
                    std::vector<std::vector<cv::Point>> filtered;
                    for (const auto& contour : inputContours) {
                        double area = cv::contourArea(contour);
                        if (area < 100.0 || area > 5000.0) continue;  // Skip too small or large cones

                        cv::Rect rect = cv::boundingRect(contour);
                        double aspect = static_cast<double>(rect.width) / rect.height;
                        if (aspect < 0.3 || aspect > 1.5) continue;

                        double extent = area / (rect.width * rect.height);  // Density of contour in bounding box
                        if (extent < 0.4) continue;

                        filtered.push_back(contour);
                    }
                    return filtered;
                };

                // Apply contour filtering for both colored cones
                std::vector<std::vector<cv::Point>> blueConts = filterContours(rawBlueConts);
                std::vector<std::vector<cv::Point>> yellowConts = filterContours(rawYellowConts);


                // Get current steering angle from message
                double steeringAngle = 0.0;
                {
                    std::lock_guard<std::mutex> lck(gsrMutex);
                    steeringAngle = gsr.groundSteering();
                }

                std::vector<int> blueXPositions;
                std::vector<int> yellowXPositions;

                // Collect blue cone X positions from lower half with area > 50 and draw bounding boxes
                for (const auto& cont : blueConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= img.rows / 2 && cv::contourArea(cont) > 50) {
                        int coneXPos = boundingBox.x + boundingBox.width / 2;
                        blueXPositions.push_back(coneXPos);
                        cv::rectangle(img, boundingBox, cv::Scalar(255, 0, 0), 2);
                    }
                }

                // Collect yellow cone X positions from lower half with area > 50 and draw bounding boxes
                for (const auto& cont : yellowConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= img.rows / 2 && cv::contourArea(cont) > 50) {
                        int coneXPos = boundingBox.x + boundingBox.width / 2;
                        yellowXPositions.push_back(coneXPos);
                        cv::rectangle(img, boundingBox, cv::Scalar(0, 255, 255), 2);
                    }
                }

                // Variable for new steering angle after calculations
                double newSteeringAngle = 0.0;

                if (!blueXPositions.empty() && !yellowXPositions.empty()) {
                    double avgBlueX = std::accumulate(blueXPositions.begin(), blueXPositions.end(), 0.0) / blueXPositions.size();
                    double avgYellowX = std::accumulate(yellowXPositions.begin(), yellowXPositions.end(), 0.0) / yellowXPositions.size();

                    double laneCenterX = (avgBlueX + avgYellowX) / 2.0;
                    double imageCenterX = static_cast<double>(img.cols) / 2.0;
                    double error = laneCenterX - imageCenterX;
                    double normalizedError = error / imageCenterX;

                    if (normalizedError < -1.0) normalizedError = -1.0;
                    else if (normalizedError > 1.0) normalizedError = 1.0;

                    // Variable for degrees car is supposed to turn 
                    double estimated = 0.002;

                    newSteeringAngle = estimated * normalizedError;
                    
                    // 
                    if (newSteeringAngle > 1.0) newSteeringAngle = 1.0;
                    else if (newSteeringAngle < -1.0) newSteeringAngle = -1.0;

                    // Check if steeringAngle is acceptable 
                    if (std::abs(steeringAngle) > 0.001) {
                        double diff = std::abs(newSteeringAngle - steeringAngle);
                        double maxDeviation = 0.09;
                        if (diff <= maxDeviation) { // Check if diff is acceptable
                            countAVG++;  // Count correct frames
                        }
                        frameCount++;  // Only count frames where real steering angle is not zero
                    }
                }

                // Print out relevant information in window
                if (VERBOSE) {
                    std::cout << "group_01;" << sampleTimeMicro
                              << ";" << newSteeringAngle
                              << ";" << steeringAngle << std::endl << std::flush;

                    cv::imshow(sharedMemory->name().c_str(), img);
                    cv::waitKey(1);
                }
            }

            // Variable for percentage 
            double correctnessPercentage = 0.0;
            if (frameCount > 0) {
                correctnessPercentage = (static_cast<double>(countAVG) / static_cast<double>(frameCount)) * 100.0;
            }

            // Print out percentage
            std::cout << "Correctness (% frames within ±0.09 steering error): "
                      << std::fixed << std::setprecision(2) << correctnessPercentage << "%" << std::endl;

            retCode = 0;
        }
        else {
            std::cerr << argv[0] << ": Shared memory not valid" << std::endl;
        }
    }

    return retCode;
}
