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
#include <ctime>
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <memory>
#include <mutex>
#include <utility>

#include "DirectionDetector.hpp"
#include "ImageProcessor.hpp" 
#include "SensorHandler.hpp"

int32_t main(int32_t argc, char **argv) {
    int32_t retCode = 1;
    
    // Parse command line arguments
    auto commandlineArguments = cluon::getCommandlineArguments(argc, argv);
    if ((0 == commandlineArguments.count("cid")) ||
        (0 == commandlineArguments.count("name")) ||
        (0 == commandlineArguments.count("width")) ||
        (0 == commandlineArguments.count("height"))) {
        
        // Print usage information
        std::cerr << argv[0] << " attaches to a shared memory area containing an ARGB image." << std::endl;
        std::cerr << "Usage:   " << argv[0] << " --cid=<OD4 session> --name=<name of shared memory area> [--verbose]" << std::endl;
        std::cerr << "         --cid:    CID of the OD4Session to send and receive messages" << std::endl;
        std::cerr << "         --name:   name of the shared memory area to attach" << std::endl;
        std::cerr << "         --width:  width of the frame" << std::endl;
        std::cerr << "         --height: height of the frame" << std::endl;
        std::cerr << "Example: " << argv[0] << " --cid=253 --name=img --width=640 --height=480 --verbose" << std::endl;
    } else {
        // Extract command line parameters
        const std::string NAME{commandlineArguments["name"]};
        const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
        const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
        const bool VERBOSE{commandlineArguments.count("verbose") != 0};
        
               // Create shared memory area for accessing the camera image
               cluon::SharedMemoryMemoryResource sharedMemory(NAME);
               if (!sharedMemory.isValid()) {
                   std::cerr << "Invalid shared memory." << std::endl;
                   return 1;
               }
       
               // Create OpenCV matrix to hold the image
               cv::Mat img(HEIGHT, WIDTH, CV_8UC4);
               ImageProcessor processor;
               DirectionDetector directionDetector;
       
               while (true) {
                   if (sharedMemory.lock()) {
                       std::memcpy(img.data, sharedMemory.getMemory(), WIDTH * HEIGHT * 4);
                       sharedMemory.unlock();
       
                       cv::Mat bgrImg;
                       cv::cvtColor(img, bgrImg, cv::COLOR_BGRA2BGR);
       
                       processor.processImage(bgrImg);
                       const cv::Rect& blueRect = processor.getLargestBlueRect();
                       const cv::Rect& yellowRect = processor.getLargestYellowRect();
       
                       directionDetector.updateDirection(blueRect, yellowRect);
       
                       cv::imshow("Processed Image", processor.getProcessedImage());
       
                       if (directionDetector.isDirectionEstablished()) {
                           std::cout << "Direction: " << directionDetector.getTrackDirection() << std::endl;
                       }
       
                       if (cv::waitKey(1) == 27) { // ESC to quit
                           break;
                       }
                   }
               }
        retCode = 0;
    }
    
    return retCode;
}