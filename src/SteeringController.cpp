#include "SteeringController.hpp"

#include <iostream>
#include <thread>
#include "cluon-complete.hpp"
#include "opendlv-standard-message-set.hpp"
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>
#include <stdexcept>

SteeringController::SteeringController(cluon::OD4Session& od4, const std::string& memoryName, uint32_t width, uint32_t height, bool verbose) :
m_od4(od4),
m_width(width),
m_height(height),
m_verbose(verbose) ,
m_steeringCalculator(m_directionDetector) {

    // Initialize the shared memory
    m_sharedMemory.reset(new cluon::SharedMemory(memoryName));

    if (m_sharedMemory && m_sharedMemory->valid()) {
        std::clog << "Attached to shared memory '"
                  << m_sharedMemory->name() << " ("
                  << m_sharedMemory->size() << " bytes)." << std::endl;
    } else {
        throw std::runtime_error("Failed to attach to shared memory");
    }

    setupOD4Triggers();
}

void SteeringController::setupOD4Triggers() {
    // Set up trigger for ground steering request
    m_od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(),
        [this](cluon::data::Envelope &&env) {
            auto gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
            // Process ground steering request if needed

        });

    // Set up trigger for voltage readings (IR sensors)
    m_od4.dataTrigger(opendlv::proxy::VoltageReading::ID(),
        [this](cluon::data::Envelope &&env) {
            auto infrared = cluon::extractMessage<opendlv::proxy::VoltageReading>(std::move(env));

            // Process sensor data based on sender stamp
            if (env.senderStamp() == 3) {
                m_sensorHandler.updateRightIR(infrared.voltage());
            } else if (env.senderStamp() == 1) {
                m_sensorHandler.updateLeftIR(infrared.voltage());
            }
        });
}

void SteeringController::run() {

    while (m_od4.isRunning()) {
        processFrame();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void SteeringController::processFrame() {
    cv::Mat img;

    // Wait for new frame notification (blocks until a new frame is available)
    m_sharedMemory->wait();

    // Get frame timestamp
    std::pair<bool, cluon::data::TimeStamp> pair = m_sharedMemory->getTimeStamp();
    cluon::data::TimeStamp sampleT = pair.second;
    int64_t timestamp = cluon::time::toMicroseconds(sampleT);
    (void)timestamp; // silence unused warning if you don't log

    // Lock shared memory and copy frame into OpenCV Mat
    m_sharedMemory->lock();
    {
        // Wrap existing data pointer as OpenCV matrix, then clone it
        cv::Mat wrapped(m_height, m_width, CV_8UC4, m_sharedMemory->data());
        img = wrapped.clone();
    }
    m_sharedMemory->unlock();

    // Process image for cone detection
    m_imageProcessor.processImage(img);

    // Update direction detection based on detected cones
    m_directionDetector.updateDirection(
        m_imageProcessor.getLargestBlueRect(),
        m_imageProcessor.getLargestYellowRect()
    );

     // Calculate steering based on detected cones and IR sensors
     double steering = m_steeringCalculator.updateSteering(
        m_sensorHandler.getRightIR(),
        m_sensorHandler.getLeftIR(),
        m_imageProcessor.getYellowConesCount(),
        m_imageProcessor.getBlueConesCount()
    );

    // Print steering value and timestamp to terminal
    std::cout << "Group_02;" << timestamp << ";" << steering << std::endl;

    // Send ground steering request message
    opendlv::proxy::GroundSteeringRequest gsr;
    gsr.groundSteering(steering);
    m_od4.send(gsr);
    // Display the processed image if verbose mode is enabled
    if (m_verbose) {
        cv::imshow(m_sharedMemory->name().c_str(), m_imageProcessor.getProcessedImage());
        cv::waitKey(1);
    }
}


// Main function remains unchanged and should be fine.
int32_t main(int32_t argc, char **argv) {
    int32_t retCode = 1;

    auto commandlineArguments = cluon::getCommandlineArguments(argc, argv);

    if ((0 == commandlineArguments.count("cid")) ||
        (0 == commandlineArguments.count("name")) ||
        (0 == commandlineArguments.count("width")) ||
        (0 == commandlineArguments.count("height"))) {

        std::cerr << argv[0] << " attaches to a shared memory area containing an ARGB image." << std::endl;
        std::cerr << "Usage:   " << argv[0] << " --cid=<OD4 session> --name=<name of shared memory area> [--verbose]" << std::endl;
        std::cerr << "         --cid:    CID of the OD4Session to send and receive messages" << std::endl;
        std::cerr << "         --name:   name of the shared memory area to attach" << std::endl;
        std::cerr << "         --width:  width of the frame" << std::endl;
        std::cerr << "         --height: height of the frame" << std::endl;
        std::cerr << "Example: " << argv[0] << " --cid=253 --name=img --width=640 --height=480 --verbose" << std::endl;
    } else {

        const std::string NAME{commandlineArguments["name"]};
        const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
        const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
        const bool VERBOSE{commandlineArguments.count("verbose") != 0};
        try{
            cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]))};

            SteeringController app(od4, NAME, WIDTH, HEIGHT, VERBOSE);
            app.run();

            retCode = 0;
        } catch (const std::exception& e) {
            std::cerr << "Exception: " << e.what() << std::endl;
        }
    }

    return retCode;
}
