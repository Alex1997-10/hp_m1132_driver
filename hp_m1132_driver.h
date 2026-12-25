#pragma once

#include <cstdint>
#include <libusb-1.0/libusb.h>
#include <string>

struct PrinterEndpoint {
    uint16_t vid = 0;
    uint16_t pid = 0;
    uint8_t interface_number = 0;
    uint8_t alternate_setting = 0;
    uint8_t bulk_out = 0;
    uint8_t bulk_in = 0;
    std::string serial;
};

bool print(const std::string &file, const std::string &queue, const PrinterEndpoint &endpoint);
