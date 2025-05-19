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
#include <cmath>

int32_t main(int32_t argc, char **argv) {
    int32_t retCode{1};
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
        // Extract the values from the command line parameters
        const std::string NAME{commandlineArguments["name"]};
        const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
        const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
        const bool VERBOSE{commandlineArguments.count("verbose") != 0};

        // Attach to the shared memory.
        std::unique_ptr<cluon::SharedMemory> sharedMemory{new cluon::SharedMemory{NAME}};
        if (sharedMemory && sharedMemory->valid()) {
            std::clog << argv[0] << ": Attached to shared memory '" << sharedMemory->name() << " (" << sharedMemory->size() << " bytes)." << std::endl;

            // Interface to a running OpenDaVINCI session where network messages are exchanged.
            // The instance od4 allows you to send and receive messages.
            cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]))};

            opendlv::proxy::GroundSteeringRequest gsr;
            std::mutex gsrMutex;
            auto onGroundSteeringRequest = [&gsr, &gsrMutex](cluon::data::Envelope &&env){
                // The envelope data structure provide further details, such as sampleTimePoint as shown in this test case:
                // https://github.com/chrberger/libcluon/blob/master/libcluon/testsuites/TestEnvelopeConverter.cpp#L31-L40
                std::lock_guard<std::mutex> lck(gsrMutex);
                gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
                //std::cout << "lambda: groundSteering = " << gsr.groundSteering() << std::endl;
            };

            od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(), onGroundSteeringRequest);

            float lateral_offset_gain = -0.5f;
            float angle_gain = -0.2f;

            // Endless loop; end the program by pressing Ctrl-C.
            while (od4.isRunning()) {
                cv::Mat img; // Data structure to hold an image.
                cv::Mat hsv_img; // Data structure to store hsv img
                cv::Mat blueConesMask; // Data structure to store image with blue cones
                cv::Mat yellowConesMask; // Data structure to store image with blue cones

                // Wait for a notification of a new frame.
                sharedMemory->wait();
                // Lock the shared memory.
                sharedMemory->lock();
                {
                cv::Mat wrapped(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
                img = wrapped.clone();
                }

                std::pair<bool, cluon::data::TimeStamp> pair = sharedMemory->getTimeStamp();
                cluon::data::TimeStamp sampleT = pair.second;
                int64_t tStamp = cluon::time::toMicroseconds(sampleT);
                sharedMemory->unlock();

                cv::cvtColor(img, hsv_img, cv::COLOR_BGR2HSV); // Convert image to HSV space
                inRange(hsv_img, cv::Scalar(100, 100, 50), cv::Scalar(130, 255, 255), blueConesMask); // Scalar: H, S, V - min Scalar2: H, S, V - max
                inRange(hsv_img, cv::Scalar(20, 100, 100), cv::Scalar(30, 255, 255), yellowConesMask); // Scalar: H, S, V - min Scalar2: H, S, V - max

                // Find contours
                std::vector<std::vector<cv::Point>> blueContours, yellowContours;
                cv::findContours(blueConesMask, blueContours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
                cv::findContours(yellowConesMask, yellowContours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

                int lower_half_start_y = img.rows / 2;
                std::vector<cv::Point2f> lower_half_blue_centers;
                std::vector<cv::Point2f> lower_half_yellow_centers;

                // Process blue contours in the lower half
                for (const auto &cont : blueContours) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= lower_half_start_y && cv::contourArea(cont) > 50) {
                        cv::Moments moments = cv::moments(cont);
                        if (moments.m00 != 0) {
                        cv::Point2f center(moments.m10 / moments.m00, moments.m01 / moments.m00);
                        lower_half_blue_centers.push_back(center);
                        cv::circle(img, center, 5, cv::Scalar(255, 0, 0), -1); // Mark center
                        cv::rectangle(img, boundingBox, cv::Scalar(255, 0, 0), 2); // Blue box
                        }
                    }
                }

                // Process yellow contours in the lower half
                for (const auto &cont : yellowContours) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    if (boundingBox.y >= lower_half_start_y && cv::contourArea(cont) > 50) {
                        cv::Moments moments = cv::moments(cont);
                        if (moments.m00 != 0) {
                        cv::Point2f center(moments.m10 / moments.m00, moments.m01 / moments.m00);
                        lower_half_yellow_centers.push_back(center);
                        cv::circle(img, center, 5, cv::Scalar(0, 255, 255), -1); // Mark center
                        cv::rectangle(img, boundingBox, cv::Scalar(0, 255, 255), 2); // Yellow box
                        }
                    }
                }

                float steering_angle = 0.0f;
                if (!lower_half_blue_centers.empty() && !lower_half_yellow_centers.empty()) {
                    float avg_blue_x = 0.0f;
                    for (const auto &center : lower_half_blue_centers) {
                        avg_blue_x += center.x;
                    }
                    avg_blue_x /= lower_half_blue_centers.size();

                    float avg_yellow_x = 0.0f;
                    for (const auto &center : lower_half_yellow_centers) {
                        avg_yellow_x += center.x;
                    }
                    avg_yellow_x /= lower_half_yellow_centers.size();

                    float track_center_x = (avg_blue_x + avg_yellow_x) / 2.0f;
                    float lateral_offset = (track_center_x - WIDTH / 2.0f) / (WIDTH / 2.0f);
                    float track_angle_error = (avg_yellow_x - avg_blue_x) / WIDTH;

                    steering_angle = lateral_offset * lateral_offset_gain + track_angle_error * angle_gain;
                    steering_angle = std::max(-1.0f, std::min(1.0f, steering_angle));

                    {
                        std::lock_guard<std::mutex> lck(gsrMutex);
                        // std::cout << "lambda: " << gsr.groundSteering() << std::endl;
                        std::cout << tStamp << ";" << steering_angle << std::endl;
                        // std::cout << "------------------------------" << std::endl;
                    }
                } else {
                    {
                        std::lock_guard<std::mutex> lck(gsrMutex);
                        // std::cout << "lambda: " << gsr.groundSteering() << std::endl;
                        std::cout << tStamp << ";" << 0 << std::endl;
                        // std::cout << "------------------------------" << std::endl;
                    }
                }

                // Display image on your screen.
                if (VERBOSE) {
                    cv::imshow(sharedMemory->name().c_str(), img);
                    cv::waitKey(1);
                }
            }
        }
        retCode = 0;
    }
    return retCode;
}
