#include <cassert>
#include <chrono>
#include <cmath>
#include "proximityPipeline.h"



void test_normal_braking_release(){
    const auto t0 = ProximityPipeline::TimePoint{};
    ProximityPipeline pipeline {5, 5, 25.0f, std::chrono::milliseconds(3000), t0};
    pipeline.process_measurement({0, 23.0f}, t0);
    pipeline.process_measurement({2, 22.0f}, t0);
    pipeline.process_measurement({4, 20.0f}, t0);
    assert(pipeline.brake_engaged() == true);
    assert(pipeline.failsafe_active() == false);
    pipeline.process_measurement({6, 26.0f}, t0);
    pipeline.process_measurement({8, 30.0f}, t0);
    pipeline.process_measurement({10, 40.0f}, t0);
    assert(pipeline.brake_engaged() == true);
    pipeline.process_measurement({12, 45.0f}, t0);
    pipeline.process_measurement({14, 45.0f}, t0);
    assert(pipeline.brake_engaged() == false);
    assert(pipeline.failsafe_active() == false);

}

void test_stale_failsafe(){
    
    const auto t0 = ProximityPipeline::TimePoint{};
    ProximityPipeline pipeline {5, 5, 25.0f, std::chrono::milliseconds(3), t0};
    assert(pipeline.update_stale(t0 + std::chrono::milliseconds(5)) == true);
    pipeline.update_stale(t0 + std::chrono::milliseconds(5));
    assert(pipeline.is_stale() == true);
    assert(pipeline.failsafe_active() == true);
    assert(pipeline.brake_engaged() == true);
    const PipelineStepResult step = pipeline.process_measurement({100, 40.0f}, t0 +  std::chrono::milliseconds(6));
    assert(step.outcome == SampleOutcome::Accepted);
    assert(step.recovered_from_stale == true);
    assert(step.brake_engaged == true);
    assert(step.failsafe_active == true);
    assert(pipeline.is_stale() == false);
    


}

int main(){
    test_normal_braking_release();
    test_stale_failsafe();
}