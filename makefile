TARGET = a.out

CXX = g++
CXXFLAGS = -std=c++17 -Wall

LIBS = $(shell pkg-config --libs libusb-1.0)
INCLUDES = $(shell pkg-config --cflags libusb-1.0)

all:
	$(CXX) $(CXXFLAGS) $(INCLUDES) main.cpp -o $(TARGET) $(LIBS)

clean:
	rm -f $(TARGET)

