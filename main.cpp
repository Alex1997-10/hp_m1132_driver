#include "hp_m1132_driver.h"

int main() {
    libusb_context *ctx = nullptr;

    if (libusb_init(&ctx) != 0) {
        std::cout << "libusb_init failed\n";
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
        std::cout << "HP not founded\n";
        libusb_free_device_list(devices, 1);
        libusb_exit(ctx);
        return 1;
    }

    libusb_device_handle *handle = nullptr;
    libusb_open(hp, &handle);

    libusb_config_descriptor *config = nullptr;

    int result = libusb_get_active_config_descriptor(hp, &config);
    if (result != 0) {
        return 1;
    }

    bool found_printer = false;
    bool found_scan = false;

    for (int i = 0; i < config->bNumInterfaces && !found_printer; ++i) {
        const libusb_interface &interface = config->interface[i];

        for (int j = 0; j < interface.num_altsetting; ++j) {
            const libusb_interface_descriptor &desc = interface.altsetting[j];

            if (desc.bInterfaceClass == 7 && desc.bInterfaceSubClass == 1) {
                std::cout << "Printer interface: " << static_cast<int>(desc.bInterfaceNumber) << '\n';

                for (int k = 0; k < desc.bNumEndpoints; ++k) {
                    const libusb_endpoint_descriptor &endpoint = desc.endpoint[k];

                    // Bulk endpoint?
                    bool is_bulk = (endpoint.bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) == LIBUSB_TRANSFER_TYPE_BULK;

                    bool is_out = (endpoint.bEndpointAddress & LIBUSB_ENDPOINT_IN) == 0;
                    bool is_in = (endpoint.bEndpointAddress & LIBUSB_ENDPOINT_IN) != 0;

                    if (is_bulk && is_out) {
                        std::cout << "Found Bulk OUT endpoint: 0x" << std::hex << static_cast<int>(endpoint.bEndpointAddress) << std::dec << '\n';

                        // Вот этот endpoint нам понадобится
                        // для отправки данных принтеру.

                        print(desc, endpoint, handle);
                        found_printer = true;
                        break;
                    }
                    if (is_bulk && is_in) {
                        // нашли Bulk IN
                        found_scan = true;
                        break;
                    }
                }
            }
        }
        if (found_printer = true || )
    }

    libusb_free_config_descriptor(config);

    libusb_close(handle);
    libusb_free_device_list(devices, 1);
    libusb_exit(ctx);
    return 0;
}

