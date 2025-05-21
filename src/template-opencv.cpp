#include "cluon-complete.hpp"
#include "opendlv-standard-message-set.hpp"

#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include <torch/script.h> // TorchScript

#include <iostream>
#include <memory>
#include <mutex>
#include <cmath>  // for fabs

int correct = 0;
int all = 0;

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
        // Extract the values from the command line parameters
        const std::string NAME{commandlineArguments["name"]};
        const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(commandlineArguments["width"]))};
        const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(commandlineArguments["height"]))};
        const bool VERBOSE{commandlineArguments.count("verbose") != 0};

    // Load TorchScript model
    torch::jit::script::Module model;
    try {
        model = torch::jit::load("steering_model.pt");
        model.to(torch::kCPU);
        std::cout << "[INFO] Model loaded successfully.\n";
    } catch (const c10::Error& e) {
        std::cerr << "[ERROR] Failed to load model: " << e.what() << std::endl;
        return retCode;
    }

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

            // Endless loop; end the program by pressing Ctrl-C.
            while (od4.isRunning()) {

        cv::Mat img;

        sharedMemory->wait();

        sharedMemory->lock();
            {
                    // Copy the pixels from the shared memory into our own data structure.
                    cv::Mat wrapped(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
                    img = wrapped.clone();
                }
                
                std::pair<bool, cluon::data::TimeStamp> pair = sharedMemory->getTimeStamp();
                cluon::data::TimeStamp sampleT = pair.second;
                int64_t tStamp = cluon::time::toMicroseconds(sampleT);

        cv::Mat frameBGRA(HEIGHT, WIDTH, CV_8UC4, sharedMemory->data());
        cv::Mat frame = frameBGRA.clone();  // clone safely before unlock
        sharedMemory->unlock();

        // Preprocess: convert to grayscale & resize
        cv::Mat gray;
        cv::cvtColor(frame, gray, cv::COLOR_BGRA2GRAY);
        cv::resize(gray, gray, cv::Size(200, 66));  // match training

        // Normalize and convert to tensor
        torch::Tensor input = torch::from_blob(
            gray.data, {1, 1, 66, 200}, torch::kUInt8
        ).to(torch::kFloat32).div(255.0);

        // Run inference
        at::Tensor output = model.forward({input}).toTensor();
        double prediction = output.item<double>();

       {
                std::lock_guard<std::mutex> lck(gsrMutex);
                std::cout << "main: groundSteering = " << gsr.groundSteering() << std::endl;
                if(gsr.groundSteering() != 0){
                    all++;
                    double diff = fabs(gsr.groundSteering() - prediction);
                    if(diff<0.09){
                        correct++;
                    }
                }
                
        }

       std::cout << "group_01;" << tStamp << ";Prediction: " << prediction << std::endl;

       if (VERBOSE)
                {
                    cv::imshow(sharedMemory->name().c_str(), img);
                    cv::waitKey(1);
                }
    }

    std::cout << "Correct guesses[within -0.09;+0.09]: " <<  correct << std::endl;
    std::cout << "Number of GroundSteeringRequest, which is not zero: "<< all << std::endl;

    double percentage = (correct/(double) all) * 100;

    std::cout << "Percentage success rate: " << percentage << std::endl; 

    return 0;
    }
}
}
