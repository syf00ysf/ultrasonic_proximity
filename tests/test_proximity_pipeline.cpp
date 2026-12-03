#include <cassert>
#include <chrono>
#include <cmath>
#include "proximityPipeline.h"

using namespace std::chrono_literals;

constexpr auto kStaleAfter = 3000ms;

void test_normal_braking_release(){
    const auto t0 = ProximityPipeline::TimePoint{};
    ProximityPipeline pipeline {5, 5, 25.0f, kStaleAfter, t0};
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
    auto now = t0;
    ProximityPipeline pipeline {5, 5, 25.0f, kStaleAfter, t0};
    now += 3100ms;
    assert(pipeline.update_stale(now) == true);
    assert(pipeline.update_stale(now) == false);
    assert(pipeline.is_stale() == true);
    assert(pipeline.failsafe_active() == true);
    assert(pipeline.brake_engaged() == true);

    now += 100ms;
    const auto first_clear = pipeline.process_measurement({100, 40.0f}, now);
    assert(first_clear.outcome == SampleOutcome::Accepted);
    assert(first_clear.recovered_from_stale == true);
    assert(first_clear.brake_engaged == true);
    assert(first_clear.failsafe_active == true);
    assert(pipeline.is_stale() == false);

    now += 100ms;
    const auto second_clear = pipeline.process_measurement({200, 45.0f}, now);
    assert(second_clear.recovered_from_stale == false);
    assert(second_clear.brake_engaged == true);
    assert(second_clear.failsafe_active == true);

    now += 100ms;
    const auto third_clear = pipeline.process_measurement({300, 50.0f}, now);
    assert(third_clear.failsafe_active == false);
    assert(third_clear.brake_engaged == false);
    assert(third_clear.filtered_distance_cm == 45.0f);

    now += kStaleAfter;
    assert(pipeline.update_stale(now) == true);

    now += 100ms;
    auto filter_reset = pipeline.process_measurement({400, 10.0f}, now);
    assert(filter_reset.brake_engaged == true);
    assert(filter_reset.failsafe_active == true);
    assert(filter_reset.recovered_from_stale == true);
    assert(filter_reset.filtered_distance_cm == 10.0f);
    assert(filter_reset.timestamp_status == TimestampStatus::Normal);

}

void test_timestamp_discontinuity_enters_failsafe(){
    const auto t0 = ProximityPipeline::TimePoint{};
    auto now = t0;
    ProximityPipeline pipeline {5, 5, 25.0f, kStaleAfter, t0};

    auto step = pipeline.process_measurement({100, 40.0f}, now);
    now += 100ms;
    step = pipeline.process_measurement({200, 45.0f}, now);
    now += 100ms;
    step = pipeline.process_measurement({300, 50.0f}, now);
    now += 100ms;
    step = pipeline.process_measurement({10, 40.0f}, now);
    assert(step.filtered_distance_cm == 40.0f);
    assert(step.outcome == SampleOutcome::Accepted);
    assert(step.timestamp_status == TimestampStatus::Discontinuity);
    assert(step.failsafe_active == true);
    assert(step.brake_engaged == true);
    now += 100ms;
    step = pipeline.process_measurement({20, 45.0f}, now);
    assert(step.timestamp_status == TimestampStatus::Normal);
    assert(step.failsafe_active == true);
    now += 100ms;
    step = pipeline.process_measurement({30, 50.0f}, now);
    assert(step.failsafe_active == false);
    assert(step.brake_engaged == false);

}

void test_duplicate_timestamp_ignored() {
    const auto t0 = ProximityPipeline::TimePoint{};
    auto now = t0;
    ProximityPipeline pipeline {5, 5, 25.0f, kStaleAfter, t0};

    auto step = pipeline.process_measurement({100, 40.0f}, now);
    now += 100ms;
    step = pipeline.process_measurement({200, 45.0f}, now);
    now += 100ms;
    step = pipeline.process_measurement({200, 10.0f}, now);
    assert(step.outcome == SampleOutcome::DuplicateTimestamp);
    assert(step.timestamp_status == TimestampStatus::Duplicate);
    assert(step.filtered_distance_cm ==  0.0f);
    assert(step.brake_engaged == false);
    assert(step.failsafe_active == false);
    step = pipeline.process_measurement({300, 45.0f}, now);
    assert(step.filtered_distance_cm ==  45.0f);
    now += 2000ms;
    step = pipeline.process_measurement({300, 10.0f}, now);
    now += 1000ms;
    assert(pipeline.update_stale(now) == true);
}

void test_invalid_distance_does_not_refresh_staleness() {
    const auto t0 = ProximityPipeline::TimePoint{};
    auto now = t0;
    ProximityPipeline pipeline {5, 5, 25.0f, kStaleAfter, t0};

    auto step = pipeline.process_measurement({100, 40.0f}, now);
    now += 2000ms;
    step = pipeline.process_measurement({2100, 0.0f}, now);
    assert(step.outcome == SampleOutcome::InvalidDistance);
    assert(step.filtered_distance_cm == 0.0f);
    assert(step.timestamp_status == TimestampStatus::Normal);
    now += 1000ms;
    assert(pipeline.update_stale(now) == true);
    step = pipeline.process_measurement({1500, 50.0f}, now);
    assert(step.timestamp_status == TimestampStatus::Discontinuity);

}


int main(){
    test_normal_braking_release();
    test_stale_failsafe();
    test_timestamp_discontinuity_enters_failsafe();
    test_duplicate_timestamp_ignored();
    test_invalid_distance_does_not_refresh_staleness();
   
}