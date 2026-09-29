#include "hp_m1132_driver.h"

int main() {
    libusb_context *ctx = NULL;

    if (libusb_init(&ctx) != 0) {
        printf("libusb_init failed\n");
        return 1;
    }

    printf("libusb worked\n");
    libusb_exit(ctx);
    return 0;
}

