# Ultrasonic Proximity Pipeline

A C++20 real-time proximity sensing and fail-safe decision pipeline for ultrasonic rangefinders. It combines live POSIX serial acquisition, clock-injected deterministic state transitions, signal filtering, offline log characterization, and sanitizer-checked unit tests.

**Current milestone:** live serial ingestion driving a deterministic, fail-safe `ProximityPipeline`, alongside an extracted offline analysis/plotting workflow (`analyze_logs` + `plot_compare.py`). The brake and fail-safe outputs are software decision states, not physical motor/actuator control.

```text
Live POSIX Serial (termios + poll, 9600 baud)
        │  Measurement {timestamp_ms, distance_cm}
        ▼
ProximityPipeline (clock-injected steady_clock::time_point)
  ├── 1. Staleness watchdog: update_stale(now) → enter_failsafe() after stale_after (3000 ms)
  ├── 2. Monotonic timestamp check: FirstReading | Normal | Duplicate (drop) | Discontinuity (filter reset + failsafe)
  ├── 3. Physical range validation: finite & [2, 400] cm (invalid echoes do not refresh staleness)
  ├── 4. Stale recovery: reset median filter when resuming after prior valid readings
  ├── 5. Median filter (window = 5)
  └── 6. UltrasonicScanner (window = 5, threshold = 25 cm):
          • Normal mode:   brake ON when ≥ 3 of latest 5 readings < threshold
          • Failsafe mode: brake stays ON until ≥ 3 of latest 5 readings ≥ threshold (NaN-safe)
```

## What is implemented

- **`ProximityPipeline`** (`include/proximityPipeline.h`, `src/proximityPipeline.cpp`): Decouples per-sample decision logic from serial I/O and wall-clock calls via injected `std::chrono::steady_clock::time_point`. Returns a structured `PipelineStepResult` (`SampleOutcome`, `TimestampStatus`, `recovered_from_stale`, `filtered_distance_cm`, `brake_engaged`, `failsafe_active`).
- **Live Serial Reader** (`include/serialReader.h`, `src/serialReader.cpp`): Non-blocking POSIX serial setup (`B9600`, raw mode) with `poll()`-bounded 250 ms read timeouts, partial-line preservation across timeouts (`SerialReaderState`), and strict two-field parsing (`MeasurementReady`, `InvalidLine`, `Timeout`, `Disconnected`, `Error`).
- **Input & Clock Validation**:
  - `measurementValidation`: accepts finite distances in `[2, 400]` cm.
  - `timestampValidation`: classifies `FirstReading`, `Normal`, `Duplicate`, and `Discontinuity` independently of acoustic echo validity so MCU reboots are not missed during bad echoes.
- **Ring Buffer & Filters**:
  - `RingBuffer<T>` (`include/ultrasonicBuffer.h`): Fixed-capacity circular buffer with Rule-of-5 ownership and O(1) zero-allocation `clear()`.
  - `MovingAverageFilter<T>`, `ExponentialMovingAverageFilter<T>`, and `MedianFilter<T>` with `update()` and `reset()`.
- **Fail-Safe Quorum Scanner** (`include/ultrasonicScanner.h`): 3-of-5 proximity decision with distinct `reset()` and `enter_failsafe()` semantics. In fail-safe mode, the brake remains latched until three clear readings (`>= threshold_cm`) arrive; `NaN` cannot satisfy either quorum.
- **Offline Characterization & Plotting** (`tools/analyze_logs.cpp`, `plot_compare.py`): Computes jitter/corruption statistics (`UltrasonicCharacterizer`), replays saved recordings through MA/EMA/Median filters and `UltrasonicScanner`, and generates comparison plots.
- **Automated Test Suite (`make test`)**: 8 assertion-based C++20 test suites compiled with `-Wall -Wextra -g -fsanitize=$(SANITIZERS)` (defaults to UBSan `undefined`).

## Offline Filter Comparison Results

Two-column logs contain `timestamp_ms distance_cm` with no header. Hardware recordings have approximately 1,030 ms between readings. The stationary recording used a 50 cm reference placement; the moving recording has no independent time-varying ground truth. Files prefixed `synthetic_` are controlled experiments — see [the experiment description](Data/synthetic_spike_step_100.md).

### Stationary variation

| Method | Standard deviation |
|---|---:|
| Raw | 0.47 cm |
| MA window 3 | 0.33 cm |
| MA window 5 | 0.29 cm |
| MA window 10 | 0.24 cm |
| EMA alpha 0.5 | 0.32 cm |
| Median window 5 | 0.45 cm |

Lower variation does not establish lower bias or better step-response time. The raw mean is ~49.33 cm against the 50 cm reference.

### Synthetic spike and sustained step

100 readings, 1 s apart: true distance starts at 50 cm, an erroneous 150 cm spike occurs at 20 s, and true distance drops to 20 cm at 50 s and remains there.

| Method | Output at isolated spike (truth: 50 cm) | Delay to within 1 cm of 20 cm after step |
|---|---:|---:|
| MA window 10 | 60 cm | 9 s |
| EMA alpha 0.5 | 100 cm | 4 s |
| Median window 5 | 50 cm | 2 s |

Replaying the median-filtered output through `UltrasonicScanner` (threshold 25 cm, window 5) asserts the brake at **54,000 ms** (2 s median step delay + 2 s to collect three close readings).

![Synthetic filter comparison](Data/compare_synthetic.png)

[Moving comparison](Data/compare_moving.png) · [Stationary comparison](Data/compare_static50.png)

## Build, test, and run

Requirements: a C++20 compiler (`g++`) and GNU Make. Plotting requires Python 3, NumPy, and Matplotlib.

```bash
# Build live serial scanner binary
make

# Build offline characterization & filter comparison tool
make tools

# Run all 8 unit test suites under UBSan (override with SANITIZERS=address,undefined)
make test

# Clean build artifacts (.o, .d, scanner, analyze_logs)
make clean
```

Header dependencies are tracked automatically via `-MMD -MP`.

```bash
# Run live serial loop (currently opens /dev/cu.usbmodem21401 for 15 accepted samples)
./scanner

# Regenerate offline filtered logs and synthetic scanner decisions
./analyze_logs

# Regenerate Matplotlib comparison plots (pass --seconds 0 for full hardware recordings)
python3 plot_compare.py
```

### Test coverage (`tests/`)

| Suite | Scope |
|---|---|
| `test_ring_buffer.cpp` | Empty/pop, overwrite wraparound, `size()`/`empty()`, `clear()` |
| `test_moving_average.cpp` | Startup ramp, rolling window, `reset()` |
| `test_exponential_moving_average.cpp` | Updates, `reset()`, alpha boundaries |
| `test_median_filter.cpp` | Odd/even windows, spike rejection, `reset()`, zero-capacity rejection |
| `test_measurement_validation.cpp` | `[2, 400]` cm boundaries, negative/out-of-range/`NaN`/`Inf` rejection |
| `test_timestamp_validation.cpp` | `FirstReading`, `Normal`, `Duplicate`, `Discontinuity` transitions |
| `test_scanner.cpp` | 3-of-5 braking & release, threshold equality, non-consecutive close readings, zero-threshold rejection, `reset()`, fail-safe latch & mixed recovery |
| `test_proximity_pipeline.cpp` | Clock-injected deterministic scenarios: normal braking/release, stale timeout → fail-safe → 3-clear recovery + mid-run filter reset, timestamp discontinuity → fail-safe, duplicate timestamp drop, invalid distance not refreshing staleness |

## Code map

- `include/`: headers for `ProximityPipeline`, `UltrasonicScanner`, `RingBuffer`, filters (`MovingAverageFilter`, `ExponentialMovingAverageFilter`, `MedianFilter`), `serialReader`, validation helpers, `UltrasonicCharacterizer`, and offline log helpers.
- `src/`: live runner (`main.cpp`) and core implementations (`proximityPipeline.cpp`, `serialReader.cpp`, `measurementValidation.cpp`, `timestampValidation.cpp`).
- `tools/analyze_logs.cpp`: offline characterization, filtering, and synthetic decision replay CLI.
- `tests/`: 8 standalone C++20 test suites executed by `make test`.
- `Data/`: saved recordings, filtered outputs, decision logs, and generated plots.
- `plot_compare.py`: Matplotlib comparison script.

## Scope and roadmap

### Current scope
- **Decision layer only:** Brake and fail-safe outputs represent software safety states rather than physical actuator control.
- **Single-sensor serial harness:** The live runner currently targets a single macOS serial device (`/dev/cu.usbmodem21401`) over 9600-baud ASCII framing.
- **Monotonic clock assumption:** `valid_timestamp()` treats any backward timestamp jump as a discontinuity (MCU reset detection); 32-bit `millis()` wraparound (~49.7 days) is out of scope for the current prototype.

### Roadmap
- **Core hardening & zero-allocation hot path:** Eliminate per-sample heap allocations across `RingBuffer`, `UltrasonicScanner`, and `MedianFilter`, tighten ownership/capacity invariants, and verify under sanitizers.
- **Deterministic replay & latency benchmarks:** Add trace replay harnesses and p50/p95/p99 per-sample latency profiling.
- **HAL & architecture decoupling:** Separate pure C++ core logic from serial/OS transport interfaces to support hardware, offline replay, and ROS 2 adapters cleanly.
- **Dynamic occupancy & reactive safety:** Extend from 1D proximity to a probabilistic dynamic occupancy grid with temporal decay and reactive local planning.

## Author

Youssouf — [syf00ysf](https://github.com/syf00ysf)
