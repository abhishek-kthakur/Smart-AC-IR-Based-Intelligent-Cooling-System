# Host unit tests for the hardware-independent firmware logic.
#   make            build + run (C++17)
#   make cxx11      also check it builds as C++11 (ESP32 core 2.x)
# Needs only g++ or clang++ (Windows: MSYS2/MinGW or WSL).

CXX      ?= g++
SKETCH   := ../SmartAC
CORE_SRC := $(SKETCH)/schedule.cpp $(SKETCH)/auto_controller.cpp $(SKETCH)/ir_code.cpp \
            $(SKETCH)/ac_plan.cpp $(SKETCH)/button_gesture.cpp $(SKETCH)/tz.cpp
FLAGS    := -Wall -Wextra -Werror -I$(SKETCH) -I.

.PHONY: test cxx11 clean
test: core_tests
	./core_tests

core_tests: test_main.cpp mini_unity.h $(CORE_SRC) $(SKETCH)/*.h
	$(CXX) -std=gnu++17 $(FLAGS) -o $@ test_main.cpp $(CORE_SRC)

cxx11:
	$(CXX) -std=gnu++11 $(FLAGS) -o core_tests_cxx11 test_main.cpp $(CORE_SRC) && ./core_tests_cxx11

clean:
	rm -f core_tests core_tests_cxx11
