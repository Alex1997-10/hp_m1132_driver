#include <iostream>
#include <libusb-1.0/libusb.h>

const uint16_t HP_VID  = 0x03f0; // ID компании HP
const uint16_t HP_PID = 0x042a; // ID модели M1132

void print (libusb_interface_descriptor desc, libusb_interface_descriptor endpoint, libusb_device_handle *handle) {
    
}