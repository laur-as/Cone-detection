#include "SteeringApplication.hpp"

#include <iostream>
#include <thread>
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>
#include <stdexcept>

// Constructor implementation
SteeringApplication(cluon::OD4Session& od4, 
    const std::string& memoryName,
    uint32_t width, uint32_t height,
    bool verbose) :
m_od4(od4),
m_width(width),
m_height(height),
m_verbose(verbose) {

// Initialize the shared memory
m_sharedMemory.reset(new cluon::SharedMemory(memoryName));

if (m_sharedMemory && m_sharedMemory->valid()) {
std::clog << "Attached to shared memory '" 
  << m_sharedMemory->name() << " (" 
  << m_sharedMemory->size() << " bytes)." << std::endl;
} else {
throw std::runtime_error("Failed to attach to shared memory");
}

// Set up data triggers for OD4 session
setupOD4Triggers();
}
void setupOD4Triggers() {
    // Set up trigger for ground steering request
    m_od4.dataTrigger(opendlv::proxy::GroundSteeringRequest::ID(), 
        [this](cluon::data::Envelope &&env) {
            auto gsr = cluon::extractMessage<opendlv::proxy::GroundSteeringRequest>(std::move(env));
            // Process ground steering request if needed
            // (In the original code, this was just stored but not used)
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


void SteeringApplication::run() {
    setupOD4Triggers();

    while (true) {
        processFrame();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void SteeringApplication::processFrame() {
    if (!m_sharedMemory || !m_sharedMemory->valid()) return;

    cv::Mat frame(m_height, m_width, CV_8UC4);

    if (m_sharedMemory->lock()) {
        std::memcpy(frame.data, m_sharedMemory->data(), m_width * m_height * 4);
        m_sharedMemory->unlock();

        cv::Mat bgrFrame;
        cv::cvtColor(frame, bgrFrame, cv::COLOR_BGRA2BGR);

        m_imageProcessor.processImage(bgrFrame);

        const auto& blueRect = m_imageProcessor.getLargestBlueRect();
        const auto& yellowRect = m_imageProcessor.getLargestYellowRect();

        m_directionDetector.updateDirection(blueRect, yellowRect);

        m_steeringController.calculateSteering(
            m_sensorHandler.getRightIR(),
            m_sensorHandler.getLeftIR(),
            m_imageProcessor.getBlueConesCount(),
            m_imageProcessor.getYellowConesCount()
        );

        if (m_verbose) {
            std::cout << "Steering: " << m_steeringController.getCurrentSteering()
                      << ", Direction: " << m_directionDetector.getTrackDirection()
                      << std::endl;
        }

        cv::imshow("Processed Image", m_imageProcessor.getProcessedImage());
        cv::waitKey(1);
    }
}

// Main function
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
        try {
            const std::string NAME{commandlineArguments["name"]};
            const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
            const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
            const bool VERBOSE{commandlineArguments.count("verbose") != 0};

            cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(commandlineArguments["cid"]))};

            SteeringApplication app(od4, NAME, WIDTH, HEIGHT, VERBOSE);
            app.run();

            retCode = 0;
        } catch (const std::exception& e) {
            std::cerr << "Exception: " << e.what() << std::endl;
        }
    }

    return retCode;
}
