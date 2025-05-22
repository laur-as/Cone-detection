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

// define the maximum and minimum value that the steering value can be
// therefore if the calculation is over this limit we can cap out and be quite sure that a higher/lower value would not be correct
#define MAXIMUM_ANGLE 0.2500000
#define MINIMUM_ANGLE -0.2500000

// Move HSV Ranges to global variables
// Tone down saturation of blueHigh and yellowHigh based on manual experimentation from A14
cv::Scalar blueLow = cv::Scalar(80, 125, 40);
cv::Scalar blueHigh = cv::Scalar(135, 255, 180);
cv::Scalar yellowLow = cv::Scalar(15, 40, 80);
cv::Scalar yellowHigh = cv::Scalar(40, 180, 255);

// move counters for success calculation to global variables
int correctPred = 0;
int validFrames = 0;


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
