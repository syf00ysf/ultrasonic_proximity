#include <chrono>
#include <cstdio>
#include <iostream>
#include <unistd.h>
#include <cstddef>
#include "proximityPipeline.h"
#include "serialReader.h"


using namespace std::chrono_literals;



int main(){
    printf("Let's go");
    printf("\n");

    //live connection

    Measurement reading{};
    int connection = open_serial("/dev/cu.usbmodem21401");
    int valid_count = 0;
    if(connection == -1){
            printf("no connection ");
            return 1;
        } 
    
    SerialReaderState reader_state{}; 

    const size_t filter_window = 5;
    const size_t scanner_window = 5;
    const float threshold = 25.0f;
    constexpr auto kStaleAfter = 3000ms;

    const auto t0 = ProximityPipeline::Clock::now();
    ProximityPipeline pipeline {
        filter_window,
        scanner_window,
        threshold,
        kStaleAfter,
        t0
    };

    auto now = t0;

    while(valid_count < 15){
       now = ProximityPipeline::Clock::now();
       bool stale_state = pipeline.update_stale(now);
       if(stale_state){
        std::cout << "Sensor went stale and failsafe brake engaged \n";
            if(pipeline.has_valid_reading()){
                std::cout << "Too long without a valid reading... \n";
            }else{
                std::cout << "still waiting for the first valid reading... \n";
            }
       }
       
        ReadStatus read_status = read_measurement(connection, reading, reader_state);
        if(read_status == ReadStatus::MeasurementReady){
            const bool had_valid_reading = pipeline.has_valid_reading();

            now = ProximityPipeline::Clock::now();
            auto result = pipeline.process_measurement(reading, now);
            if(result.timestamp_status == TimestampStatus::Discontinuity){
                std::cout << "Timestamp discontinuity, filter reset, and scanner in failsafe \n";
            
            }
            switch(result.outcome){
                case SampleOutcome::Accepted:
                    if(result.recovered_from_stale){
                        std::cout << "Recovered from stale \n";
                        if(!had_valid_reading){
                            std::cout  << "First valid reading received... \n";
                        }
                        else{
                            std::cout << "Valid reading resumed... \n";
                        }
                    } 
                    std::cout << reading.timestamp_ms
                              << " ms | raw: " << reading.distance_cm
                              << " cm | median: " << result.filtered_distance_cm << " cm | "
                              << ( result.brake_engaged ? "Brake ON | " : "Brake OFF | ")
                              << (result.failsafe_active ? "Failsafe ON" : "Failsafe OFF") <<"\n";
                    valid_count++;
                    break;

                case SampleOutcome::DuplicateTimestamp:
                    std::cout << "Duplicate Timestamp ignored! \n";
                    continue;

                case SampleOutcome::InvalidDistance:
                    std::cout << reading.timestamp_ms
                            << "ms | invalid reading: "
                            << reading.distance_cm << "\n";
                    break;
            }

        }
        else if(read_status == ReadStatus::Timeout){
            continue;
        }
        else{
            if(read_status == ReadStatus::InvalidLine){
                std::cerr << "Serial message could not be parsed\n";
                continue;
            }else if(read_status == ReadStatus::Disconnected){
                std::cerr << "Serial connection closed\n";
            }else if(read_status == ReadStatus::Error){
                std::cerr << "Serial port read or poll error\n";
            }
            break;
        }

    }
    close(connection);
}