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
#include <numeric> 
#include <fstream> 

int32_t main(int32_t argc, char **argv) {
    int32_t retCode{1};
    std::ofstream logFile("/tmp/steering_log.csv");     
    if (!logFile.is_open()) {
        std::cerr << "ERROR: Couldn't open log file!" << std::endl;
        return 1;
    }
    logFile << "ComputedSteering,ActualSteering,AccuracyPercent\n";
    int totalPredictions = 0;
    int incorrectPredictions = 0;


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
                std::cout << "lambda: groundSteering = " << gsr.groundSteering() << std::endl;
            };

            od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(), onGroundSteeringRequest);

            // Endless loop; end the program by pressing Ctrl-C.
            while (od4.isRunning()) {

                cv::Mat img; // Data structure to hold an image.
                cv::Mat hsv_img; // Data structure to store hsv img
                cv::Mat blueConesMask; // Data structure to store image with blue cones
                cv::Mat yellowConesMask; // Data structure to store image with yellow cones

                // Wait for a notification of a new frame.
                sharedMemory->wait();
                // Lock the shared memory.
                sharedMemory->lock();
                {
                    cv::Mat wrapped(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
                    img = wrapped.clone();
                }

                sharedMemory->unlock();

                cv::cvtColor(img, hsv_img, cv::COLOR_BGR2HSV); // Convert image to HSV space

                inRange(hsv_img, cv::Scalar(100, 100, 50), cv::Scalar(130, 255, 255), blueConesMask); // Scalar: H, S, V - min Scalar2: H, S, V - max
                inRange(hsv_img, cv::Scalar(20, 100, 50), cv::Scalar(30, 255, 255), yellowConesMask); // Scalar: H, S, V - min Scalar2: H, S, V - max

                std::vector<std::vector<cv::Point>> blueConts; // Contours blue vectors
                cv::findContours(blueConesMask, blueConts, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
                std::vector<std::vector<cv::Point>> yellowConts; // Contours yellow vectors
                cv::findContours(yellowConesMask, yellowConts, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
                
                cv::Mat img_conts = img.clone();
                cv::drawContours(img_conts, blueConts, -1, cv::Scalar(0, 255, 0), 3); // Draw contours conts
                cv::drawContours(img_conts, yellowConts, -1, cv::Scalar(0, 255, 255), 3); // Draw contours conts

                // Drawing on frame
                cv::rectangle(img, cv::Point(0, HEIGHT / 2), cv::Point(WIDTH / 2, HEIGHT), cv::Scalar(255, 0, 255), 2); //left rectangle
                cv::rectangle(img, cv::Point(WIDTH / 2, HEIGHT / 2), cv::Point(WIDTH, HEIGHT), cv::Scalar(255, 255, 0), 2); //right rectangle 

                std::vector<std::vector<cv::Point>> lower_half_conts; // Contours in the lower half
                int lower_half_start_y = img.rows / 2;

                int centerXOfFrame = WIDTH / 2;
                
                std::vector<int> blueConeCentersX;  // Collects all cone center X values (blue)
                std::vector<int> yellowConeCentersX;  // Collects all cone center X values (yellow)


                for (const auto& cont : blueConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    int y = boundingBox.y;

                    if (y >= lower_half_start_y) {
                        lower_half_conts.push_back(cont);
                        if (cv::contourArea(cont) > 50) {
                            cv::rectangle(img, boundingBox, cv::Scalar(255, 0, 0), 2);
                            cv::putText(img, "Blue", boundingBox.tl(), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1);

                            int centerBlueBox = boundingBox.x + boundingBox.width / 2;
                            blueConeCentersX.push_back(centerBlueBox);
                        }
                    }
                }

                for (const auto& cont : yellowConts) {
                    cv::Rect boundingBox = cv::boundingRect(cont);
                    int y = boundingBox.y;

                    if (y >= lower_half_start_y) {
                        lower_half_conts.push_back(cont);
                        if (cv::contourArea(cont) > 50) {
                            cv::rectangle(img, boundingBox, cv::Scalar(0, 255, 255), 2);
                            cv::putText(img, "Yellow", boundingBox.tl(), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 255), 1);

                            int centerYellowBox = boundingBox.x + boundingBox.width / 2;
                            yellowConeCentersX.push_back(centerYellowBox);
                        }
                    }
                }

                int avgBlueX = !blueConeCentersX.empty() ? std::accumulate(blueConeCentersX.begin(), blueConeCentersX.end(), 0) / blueConeCentersX.size() : -1;
                int avgYellowX = !yellowConeCentersX.empty() ? std::accumulate(yellowConeCentersX.begin(), yellowConeCentersX.end(), 0) / yellowConeCentersX.size() : -1;


                int centerXOfLane = -1;
                if (avgBlueX != -1 && avgYellowX != -1) {
                    centerXOfLane = (avgBlueX + avgYellowX) / 2;
                } else if (avgBlueX != -1) {
                    centerXOfLane = avgBlueX - WIDTH / 4; // adjust constant as needed
                } else if (avgYellowX != -1) {
                    centerXOfLane = avgYellowX + WIDTH / 4;
                } else {
                    centerXOfLane = WIDTH / 2;
                }

                if (centerXOfLane != -1) {
                    int avgDistance = centerXOfLane - (WIDTH / 2);
                    float normalized = -static_cast<float>(avgDistance) / static_cast<float>(WIDTH / 2);
                    float steeringValue = std::max(-0.3f, std::min(0.3f, normalized));

                    float actualSteering;
                    bool isValidSteering = true;
                    {
                        std::lock_guard<std::mutex> lck(gsrMutex);
                        actualSteering = gsr.groundSteering();
                        
                        // Skip processing for exactly 0.0 or -0.0 steering values
                        if (actualSteering == 0.0f || 
                            (std::signbit(actualSteering) && std::abs(actualSteering) < 1e-6)) {
                            isValidSteering = false;
                            std::cout << "[Skipped] Ignoring groundSteering = " << actualSteering 
                                    << " (zero or negative zero)" << std::endl;
                        } else {
                            std::cout << "[Comparison] Computed steering: " << steeringValue 
                                    << " vs Received (main) = " << actualSteering << std::endl;
                        }
                    }

                    // Only process and log if we have a valid steering value
                    if (isValidSteering) {
                        float error = std::abs(steeringValue - actualSteering);
                        float accuracyPercent = 0.0f;

                        totalPredictions++;

                        if (error <= 0.09f) {
                            accuracyPercent = 100.0f;
                        } else {
                            float adjustedError = error - 0.09f;
                            accuracyPercent = (1.0f - (adjustedError / (0.3f - 0.09f))) * 100.0f;
                            accuracyPercent = std::max(0.0f, std::min(100.0f, accuracyPercent));
                            incorrectPredictions++;
                        }

                        std::cout << "[Accuracy] Match = " << accuracyPercent << "%" << std::endl;

                        if (logFile.is_open()) {
                            logFile << steeringValue << ","
                                   << actualSteering << ","
                                   << accuracyPercent << "\n";
                        }

                        std::cout << "[Lane Center] X = " << centerXOfLane 
                                << ", Distance to center = " << avgDistance 
                                << ", Steering value = " << steeringValue << std::endl;

                        if (steeringValue < -0.09f) {
                            std::cout << "Steer LEFT" << std::endl;
                        } else if (steeringValue > 0.09f) {
                            std::cout << "Steer RIGHT" << std::endl;
                        } else {
                            std::cout << "Go STRAIGHT" << std::endl;
                        }
                    }
                }

                {
                    std::lock_guard<std::mutex> lck(gsrMutex);
                    std::cout << "main: groundSteering = " << gsr.groundSteering() << std::endl;
                }

                if (VERBOSE) {
                    cv::imshow(sharedMemory->name().c_str(), img);
                    cv::waitKey(1);
                }
            }
        }
        retCode = 0;
    }
    if (totalPredictions > 0) {
        float wrongPercent = (static_cast<float>(incorrectPredictions) / totalPredictions) * 100.0f;
        float rightPercent = 100.0f - wrongPercent;
        std::cout << "[SUMMARY] Correct Predictions: " << rightPercent << "% of " << totalPredictions << " total predictions.\n";
    }

    logFile.close();

    return retCode;
}
