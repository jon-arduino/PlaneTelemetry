# Tests that need no board (Linux or macOS).
#   make test                       packets, geometry, flight state, alerts and a whole pretend flight
#   make screens DISPLAY=<ESP32PhoneDisplay> WEB=<ESP32WebDisplay> GFX=<Adafruit-GFX-Library>
#                                   draws every page to PNG files in build/screens (needs node)
CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined
CORE = ../src/TelemetryPacket.cpp ../src/Geo.cpp ../src/FlightState.cpp ../src/SimFlight.cpp
DISPLAY ?= ../../ESP32PhoneDisplay
WEB ?= ../../ESP32WebDisplay
GFX ?= ../../Adafruit_GFX_Library
GFX_SRC = $(shell if [ -f $(GFX)/src/Adafruit_GFX.h ]; then echo $(GFX)/src; else echo $(GFX); fi)

test:
	mkdir -p build
	$(CXX) $(CXXFLAGS) -I../src -o build/logic_test logic_test.cpp $(CORE)
	build/logic_test

screens:
	mkdir -p build
	$(CXX) -std=c++17 -w -DARDUINO=100 -I$(DISPLAY)/extras/hosttest/stubs -I$(DISPLAY)/src -I$(GFX_SRC) -I../src \
	    -o build/render render.cpp $(CORE) ../src/ui/*.cpp $(DISPLAY)/src/ESP32PhoneDisplay.cpp $(GFX_SRC)/Adafruit_GFX.cpp -lpthread
	build/render build/stream.bin
	node render.js $(WEB) build/stream.bin build/screens

.PHONY: test screens
