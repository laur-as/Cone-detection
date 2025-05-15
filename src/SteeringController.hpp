#ifndef STEERINGCONTROLLER_HPP
#define STEERINGCONTROLLER_HPP


// This class is responsible to calculate steering wheel angle based on the data recived from IR sensors and image data 
class SteeringController{
    private:
        double m_currentSteering; // last computed steering angle wheel

        static constexpr double IR_THRESHOLD =0.007; // distance of if an object is too close to IR sensors

        static constexpr double STEERING_INCREMENT=0.045; // amount to adjust if an object is too close

        static constexpr double DEFAULT_STEERING_VALUE = 0.015; // default correction if one side has no cones
    
    public: 
    // constructor to initialize steering to 0
    SteeringController() : m_currentSteering(0.0){

    }
    // this function calculated a new steering angle wheel based on the data recived from IR sensors and cones
    double calculateSteering(double rightIR,double leftIR, int rightCones, int leftCones) {

        double steering = 0.0;
        // get the vehicle away from object if too close
        if(rightIR <= IR_THRESHOLD){
            steering += STEERING_INCREMENT;
        }

        if(leftIR <= IR_THRESHOLD){
            steering -= STEERING_INCREMENT;
        }
        // if cones are missing from one side
        if(rightCones == 0){
            steering = -DEFAULT_STEERING_VALUE;
        }

        if(leftCones == 0){
            steering = DEFAULT_STEERING_VALUE;
        }

        m_currentSteering = steering;
        return steering;
    }
    // get the last calculated steeing value
        double getCurrentSteering() const {
            return m_currentSteering;
        }
    
};

#endif