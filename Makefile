CXX = g++
CXXFLAGS = -std=c++20 -Wall -O2 -Iinclude -MMD -MP -Wextra
SANITIZERS ?= undefined
TEST_CXXFLAGS = -std=c++20 -g -Wall -Wextra -fsanitize=$(SANITIZERS) -Iinclude

CORE_SRCS = src/measurementValidation.cpp src/proximityPipeline.cpp src/serialReader.cpp src/timestampValidation.cpp 
CORE_OBJS = serialReader.o measurementValidation.o timestampValidation.o proximityPipeline.o
DEPS = main.d analyze_logs.d $(CORE_OBJS:.o=.d)

scanner: main.o $(CORE_OBJS)
	$(CXX) main.o $(CORE_OBJS) -o scanner

analyze_logs: analyze_logs.o
	$(CXX) analyze_logs.o -o analyze_logs

main.o: src/main.cpp
	$(CXX) $(CXXFLAGS) -c src/main.cpp -o main.o

serialReader.o: src/serialReader.cpp
	$(CXX) $(CXXFLAGS) -c src/serialReader.cpp -o serialReader.o

measurementValidation.o: src/measurementValidation.cpp
	$(CXX) $(CXXFLAGS) -c src/measurementValidation.cpp -o measurementValidation.o

timestampValidation.o: src/timestampValidation.cpp
	$(CXX) $(CXXFLAGS) -c src/timestampValidation.cpp -o timestampValidation.o

proximityPipeline.o: src/proximityPipeline.cpp
	$(CXX) $(CXXFLAGS) -c src/proximityPipeline.cpp -o proximityPipeline.o

analyze_logs.o: tools/analyze_logs.cpp
	$(CXX) $(CXXFLAGS) -c tools/analyze_logs.cpp -o analyze_logs.o


.PHONY: test
test: 
	@tmp_dir=$$(mktemp -d); \
	trap 'rm -rf "$$tmp_dir"' EXIT; \
	set -e; \
	for src in $(CORE_SRCS); do \
		obj="$$tmp_dir/$$(basename "$$src" .cpp).o"; \
		$(CXX) $(TEST_CXXFLAGS) -c "$$src" -o "$$obj"; \
		done; \
	for file in tests/test_*.cpp; do \
		echo "Running $$file..."; \
		$(CXX) $(TEST_CXXFLAGS) $$file "$$tmp_dir"/*.o -o "$$tmp_dir/runner" && "$$tmp_dir/runner"; \
		done; \
	echo "All tests passed!"

.PHONY: tools
tools: analyze_logs
	

.PHONY: clean
clean:
	rm -f scanner main.o analyze_logs analyze_logs.o $(CORE_OBJS) $(DEPS)

-include $(DEPS)
 