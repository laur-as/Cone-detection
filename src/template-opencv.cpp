#include "cluon-complete.hpp"
#include "opendlv-standard-message-set.hpp"

#include <opencv2/imgproc/imgproc.hpp>
#include <torch/script.h> // TorchScript

#include <iostream>
#include <memory>
#include <mutex>

int32_t main(int32_t argc, char **argv) {
    int32_t retCode{1};
    auto cmdArgs = cluon::getCommandlineArguments(argc, argv);
    if ((0 == cmdArgs.count("cid")) ||
        (0 == cmdArgs.count("name")) ||
        (0 == cmdArgs.count("width")) ||
        (0 == cmdArgs.count("height"))) {
        std::cerr << argv[0] << " --cid=<OD4 session> --name=<shared memory> --width=<width> --height=<height>" << std::endl;
        return retCode;
    }

    const std::string NAME{cmdArgs["name"]};
    const uint32_t WIDTH{static_cast<uint32_t>(std::stoi(cmdArgs["width"]))};
    const uint32_t HEIGHT{static_cast<uint32_t>(std::stoi(cmdArgs["height"]))};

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

    std::unique_ptr<cluon::SharedMemory> sharedMemory{new cluon::SharedMemory{NAME}};
    if (!sharedMemory || !sharedMemory->valid()) {
        std::cerr << "[ERROR] Could not attach to shared memory: " << NAME << std::endl;
        return retCode;
    }

    std::cout << "[INFO] Attached to shared memory: " << NAME << std::endl;
    cluon::OD4Session od4{static_cast<uint16_t>(std::stoi(cmdArgs["cid"]))};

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
        float prediction = output.item<float>();

       std::cout << "group_01;" << tStamp << ";" << prediction << std::endl;
    }

    return 0;
}
