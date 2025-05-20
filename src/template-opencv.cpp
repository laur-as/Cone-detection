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

// Include the single-file, header-only middleware libcluon to create high-performance microservices
#include "cluon-complete.hpp"

// Include the OpenDLV Standard Message Set that contains messages that are usually exchanged for automotive or robotic applications
#include "opendlv-standard-message-set.hpp"

// Include the GUI and image processing header files from OpenCV
#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>

// Additional includes for CSV logging and timestamp
#include <fstream>
#include <chrono>
#include <mutex>
#include <numeric>     // for std::accumulate
#include <algorithm>

int countAVG=0;
int frames=0;
int avg;
float percent;

int32_t main(int32_t argc, char **argv) {
    int32_t retCode{1};
    // Parse the command line parameters as we require the user to specify some mandatory information on startup.
    auto commandlineArguments = cluon::getCommandlineArguments(argc, argv);
    if ( (0 == commandlineArguments.count("cid")) ||
         (0 == commandlineArguments.count("name")) ||
         (0 == commandlineArguments.count("width")) ||
         (0 == commandlineArguments.count("height")) ) {
        std::cerr << argv[0] << " attaches to a shared memory area containing an ARGB image." << std::endl;
        std::cerr << "Usage:   " << argv[0] << " --cid=<OD4 session> --name=<name of shared memory area> [--verbose]" << std::endl;
        std::cerr << "         --cid:    CID of the OD4Session to send and receive messages" << std::endl;
        std::cerr << "         --name:   name of the shared memory area to attach" << std::endl;
        std::cerr << "         --width:  width of the frame" << std::endl;
        std::cerr << "         --height: height of the frame" << std::endl;
        std::cerr << "Example: " << argv[0] << " --cid=253 --name=img --width=640 --height=480 --verbose" << std::endl;
    }
    else {
        // extract values
        const std::string NAME{commandlineArguments["name"]};
        const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
        const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
        const bool VERBOSE{commandlineArguments.count("verbose") != 0};

        // Attach to the shared memory
        std::unique_ptr<cluon::SharedMemory> sharedMemory{new cluon::SharedMemory{NAME}};
        if (sharedMemory && sharedMemory->valid()) {
            std::clog << argv[0] << ": Attached to shared memory '" << sharedMemory->name() << " (" << sharedMemory->size() << " bytes)." << std::endl;

            // Interface to a running OpenDaVINCI session where network messages are exchanged
            cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]))};

            opendlv::proxy::GroundSteeringRequest gsr;
            std::mutex gsrMutex;
            auto onGroundSteeringRequest = [&gsr, &gsrMutex](cluon::data::Envelope &&env){
                std::lock_guard<std::mutex> lck(gsrMutex);
                gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
            };

            od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(), onGroundSteeringRequest);

    float totalCorrectness = 0.0f;
int frameCount = 0;

            // Endless loop; end the program by pressing Ctrl-C
            while (od4.isRunning()) {
                cv::Mat img; // Data structure to hold an image.
                cv::Mat hsv_img; // Data structure to store hsv img
                cv::Mat blueConesMask; // Data structure to store image with blue cones
                cv::Mat yellowConesMask; //data structure to store image with yellow cones

                // Wait for a notification of a new frame
                sharedMemory->wait();
                // Lock the shared memory
                sharedMemory->lock();
                {
                    cv::Mat wrapped(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
                    frames++;
                    img = wrapped.clone();
                }

                std::pair<bool, cluon::data::TimeStamp> pair = sharedMemory->getTimeStamp();
                cluon::data::TimeStamp sampleT = pair.second;
                int64_t tStamp = cluon::time::toMicroseconds(sampleT);

                sharedMemory->unlock();

                cv::cvtColor(img, hsv_img, cv::COLOR_BGR2HSV); // Convert image to HSV space

                inRange(hsv_img, cv::Scalar(100, 100, 50), cv::Scalar(130, 255, 255), blueConesMask); // Scalar: H, S, V - min Scalar2: H, S, V - max
                inRange(hsv_img, cv::Scalar(20, 100, 100), cv::Scalar(30, 255, 255), yellowConesMask); // Scalar: H, S, V - min Scalar2: H, S, V - max

                std::vector<std::vector<cv::Point>> blueConts; // contours for blue cones
                cv::findContours(blueConesMask, blueConts, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

                std::vector<std::vector<cv::Point>> yellowConts; // contours for yellow cones
                cv::findContours(yellowConesMask, yellowConts, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

                // get current steering angle
                float steeringAngle = 0.0f;
                {
                    std::lock_guard<std::mutex> lck(gsrMutex);
                    steeringAngle = gsr.groundSteering();
                }

                // retrieve timestamp in milliseconds since epoch
                int64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
                    std::vector<int> blueXPositions;
                    std::vector<int> yellowXPositions;

                // get blue cones in lower half with area > 50 and draw boxes for them
                for (const auto& cont : blueConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= img.rows / 2 && cv::contourArea(cont) > 50) {
                        int coneXPos = boundingBox.x + boundingBox.width / 2;
                        blueXPositions.push_back(coneXPos);
                        cv::rectangle(img, boundingBox, cv::Scalar(255, 0, 0), 2);
                    }
                }

                float newSteeringAngle = 0.0f; // default new steering wheel angle value
                
                for (const auto& cont : yellowConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= img.rows / 2 && cv::contourArea(cont) > 50) {
                        int coneXPos = boundingBox.x + boundingBox.width / 2;
                        yellowXPositions.push_back(coneXPos);
                        cv::rectangle(img, boundingBox, cv::Scalar(0, 255, 255), 2);
                    }
                }

                //float correctness = 0.0f; // declare value of correctness until new value is declared

                if (!blueXPositions.empty() && !yellowXPositions.empty()) {
                    float avgBlueX = std::accumulate(blueXPositions.begin(), blueXPositions.end(), 0.0f) / blueXPositions.size();
                    float avgYellowX = std::accumulate(yellowXPositions.begin(), yellowXPositions.end(), 0.0f) / yellowXPositions.size();

                    float laneCenterX = (avgBlueX + avgYellowX) / 2.0f;
                    float imageCenterX = static_cast<float>(img.cols) / 2.0f;
                    float error = laneCenterX - imageCenterX;
                    float normalizedError = error / imageCenterX;


                    float estimatedSteeringAngle = 0.41f;
                    newSteeringAngle = estimatedSteeringAngle * normalizedError;

                    if (newSteeringAngle > 1.0f) newSteeringAngle = 1.0f;
                    else if (newSteeringAngle < -1.0f) newSteeringAngle = -1.0f;

                    float diff = std::abs(newSteeringAngle - steeringAngle);
                float maxDeviation = 0.09f;

                // Clamp correctness between 0 and 100
                if(diff <= maxDeviation){
                    countAVG++;
                }


                float correctness = 100.0f - (diff / maxDeviation) * 100.0f;
                if (correctness < 0.0f) correctness = 0.0f;

                totalCorrectness += correctness;
                frameCount++;

                


                if (VERBOSE) {
                    std::cout << "group_01;" << tStamp
                            << ";" << newSteeringAngle 
                               << std::endl;
                            
                }

                }

                if (VERBOSE) {
                    cv::imshow(sharedMemory->name().c_str(), img);
                    cv::waitKey(1);
                }
            }
            float avgCorrectness = totalCorrectness / static_cast<float>(frameCount);
            //percent = countAVG/(float)frames;
            std::cout << avgCorrectness << std::endl;
            retCode = 0;
        }
        else {
            std::cerr << argv[0] << ": Shared memory not valid" << std::endl;
        }
    }
    return retCode;
}
