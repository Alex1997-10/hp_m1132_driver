#include "hp_m1132_driver.h"

int main() {
    libusb_context *ctx = nullptr;

    if (libusb_init(&ctx) != 0) {
        printf("libusb_init failed\n");
        return 1;
    }

    libusb_device **devices;
    int count = libusb_get_device_list(ctx, &devices);

    libusb_device *hp = nullptr;
    for (int i = 0; i < count; i++) {
        struct libusb_device_descriptor desc;
        if (libusb_get_device_descriptor(devices[i], &desc) == 0) { 
            if (desc.idVendor == HP_VID && desc.idProduct == HP_PID) {
                hp = devices[i];
            }
        }
    }

    if (hp == nullptr) {
        printf("HP not founded\n");
        libusb_free_device_list(devices, 1);
        libusb_exit(ctx);
        return 1;
    }

    libusb_device_handle *handle = nullptr;
    libusb_open(hp, &handle);



    libusb_close(handle);
    libusb_free_device_list(devices, 1);
    libusb_exit(ctx);
    return 0;
}

