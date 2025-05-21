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

#include <fstream>
#include <chrono>
#include <mutex>
#include <numeric>
#include <algorithm>
#include <iomanip>  // for std::setprecision
#include <sstream>  // for std::ostringstream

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

        std::unique_ptr<cluon::SharedMemory> sharedMemory{new cluon::SharedMemory{NAME}};
        if (sharedMemory && sharedMemory->valid()) {
            std::clog << argv[0] << ": Attached to shared memory '" << sharedMemory->name()
                      << " (" << sharedMemory->size() << " bytes)." << std::endl;

            cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]))};

            // Subscribe to GroundSteeringRequest
            opendlv::proxy::GroundSteeringRequest gsr;
            std::mutex gsrMutex;
            auto onGroundSteeringRequest = [&gsr, &gsrMutex](cluon::data::Envelope &&env) {
                std::lock_guard<std::mutex> lck(gsrMutex);
                gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
            };
            od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(), onGroundSteeringRequest);

            int countAVG = 0;
            int frameCount = 0;
            int totalFrames = 0;

            while (od4.isRunning()) {
                cv::Mat img, hsv_img, blueConesMask, yellowConesMask;

                sharedMemory->wait();
                sharedMemory->lock();
                {
                    cv::Mat wrapped(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
                    totalFrames++;
                    img = wrapped.clone();
                }
                auto [validTS, sampleT] = sharedMemory->getTimeStamp();
                int64_t sampleTimeMicro = cluon::time::toMicroseconds(sampleT);
                sharedMemory->unlock();

                cv::cvtColor(img, hsv_img, cv::COLOR_BGR2HSV);

                // Blue cones mask
                cv::inRange(hsv_img, cv::Scalar(85, 50, 40), cv::Scalar(150, 255, 255), blueConesMask);
                // Yellow cones mask — wider hue and saturation range
                cv::inRange(hsv_img, cv::Scalar(10, 50, 70), cv::Scalar(45, 255, 255), yellowConesMask);

                cv::morphologyEx(blueConesMask, blueConesMask, cv::MORPH_CLOSE, cv::Mat(), cv::Point(-1, -1), 2);
                cv::morphologyEx(yellowConesMask, yellowConesMask, cv::MORPH_CLOSE, cv::Mat(), cv::Point(-1, -1), 2);

                // Find contours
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
                        float aspect = static_cast<float>(rect.width) / rect.height;
                        if (aspect < 0.3 || aspect > 1.5) continue;

                        double extent = area / (rect.width * rect.height);  // Density of contour in bounding box
                        if (extent < 0.4) continue;

                        filtered.push_back(contour);
                    }
                    return filtered;
                };

                std::vector<std::vector<cv::Point>> blueConts = filterContours(rawBlueConts);
                std::vector<std::vector<cv::Point>> yellowConts = filterContours(rawYellowConts);


                // Get current steering angle from message
                float steeringAngle = 0.0f;
                {
                    std::lock_guard<std::mutex> lck(gsrMutex);
                    steeringAngle = gsr.groundSteering();
                }

                // Current UTC timestamp in ms since epoch
                int64_t utcTimestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();

                std::vector<int> blueXPositions;
                std::vector<int> yellowXPositions;

                // Collect blue cone X positions from lower half with area > 50 and draw bounding boxes
                for (const auto& cont : blueConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= img.rows / 2 && cv::contourArea(cont) > 50) {
                        int coneXPos = boundingBox.x + boundingBox.width / 2;
                        blueXPositions.push_back(coneXPos);
                        cv::rectangle(img, boundingBox, cv::Scalar(255, 0, 0), 2);
                        cv::putText(img, "( " + std::to_string(coneXPos) + " )", boundingBox.tl(), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);
                    }
                }

                // Collect yellow cone X positions from lower half with area > 50 and draw bounding boxes
                for (const auto& cont : yellowConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= img.rows / 2 && cv::contourArea(cont) > 50) {
                        int coneXPos = boundingBox.x + boundingBox.width / 2;
                        yellowXPositions.push_back(coneXPos);
                        cv::rectangle(img, boundingBox, cv::Scalar(0, 255, 255), 2);
                        cv::putText(img, "( " + std::to_string(coneXPos) + " )", boundingBox.tl(), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);
                    }
                }

                float newSteeringAngle = 0.0f;

                if (!blueXPositions.empty() && !yellowXPositions.empty()) {
                    float avgBlueX = std::accumulate(blueXPositions.begin(), blueXPositions.end(), 0.0f) / blueXPositions.size();
                    float avgYellowX = std::accumulate(yellowXPositions.begin(), yellowXPositions.end(), 0.0f) / yellowXPositions.size();

                    float laneCenterX = (avgBlueX + avgYellowX) / 2.0f;
                    float imageCenterX = static_cast<float>(img.cols) / 2.0f;
                    float error = laneCenterX - imageCenterX;
                    float normalizedError = error / imageCenterX;

                    if (normalizedError < -1.0f) normalizedError = -1.0f;
                    else if (normalizedError > 1.0f) normalizedError = 1.0f;

                    float estimated = 0.002f;

                    newSteeringAngle = estimated * normalizedError;

                    if (newSteeringAngle > 1.0f) newSteeringAngle = 1.0f;
                    else if (newSteeringAngle < -1.0f) newSteeringAngle = -1.0f;

                    if (std::abs(steeringAngle) > 0.001f) {
                        float diff = std::abs(newSteeringAngle - steeringAngle);
                        float maxDeviation = 0.09f;
                        if (diff <= maxDeviation) {
                            countAVG++;  // count correct frames
                        }
                        frameCount++;  // Only count frames where real steering angle is not zero
                    }
                }

                std::cout << "group_01;" << sampleTimeMicro
                              << ";" << newSteeringAngle
                              << ";" << steeringAngle << std::endl << std::flush;

                cv::putText(img, "group_01;" + std::to_string(sampleTimeMicro) + ";" + std::to_string(newSteeringAngle) + ";" + std::to_string(steeringAngle), cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(255, 255, 255), 2);

                if (VERBOSE) {
                    cv::imshow(sharedMemory->name().c_str(), img);
                    cv::waitKey(1);
                }
            }

            float correctnessPercentage = 0.0f;
            if (frameCount > 0) {
                correctnessPercentage = (static_cast<float>(countAVG) / static_cast<float>(frameCount)) * 100.0f;
            }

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
