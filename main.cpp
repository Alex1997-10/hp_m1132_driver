#include "hp_m1132_driver.h"

#include <cerrno>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <vector>
#include <sstream>
#include <optional>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

int run(const std::vector<std::string> &args) {
    pid_t child = fork();
    if (child < 0) {
        std::cerr << "fork: " << std::strerror(errno) << '\n';
        return -1;
    }
    if (child == 0) {
        std::vector<char *> argv;
        for (const auto &arg : args) argv.push_back(const_cast<char *>(arg.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        std::cerr << args[0] << ": " << std::strerror(errno) << '\n';
        _exit(127);
    }
    int status = 0;
    if (waitpid(child, &status, 0) < 0) {
        std::cerr << "waitpid: " << std::strerror(errno) << '\n';
        return -1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

std::string capture(const std::vector<std::string> &args) {
    int channel[2];
    if (pipe(channel) != 0) return {};
    pid_t child = fork();
    if (child < 0) {
        close(channel[0]); close(channel[1]);
        return {};
    }
    if (child == 0) {
        close(channel[0]);
        dup2(channel[1], STDOUT_FILENO);
        close(channel[1]);
        std::vector<char *> argv;
        for (const auto &arg : args) argv.push_back(const_cast<char *>(arg.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    close(channel[1]);
    std::string output;
    char buffer[4096];
    ssize_t size;
    while ((size = read(channel[0], buffer, sizeof(buffer))) > 0) output.append(buffer, size);
    close(channel[0]);
    int status = 0;
    if (waitpid(child, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) return {};
    return output;
}

std::string decoded(const std::string &value) {
    std::string result;
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            try {
                result += static_cast<char>(std::stoi(value.substr(i + 1, 2), nullptr, 16));
                i += 2;
                continue;
            } catch (...) {}
        }
        result += value[i];
    }
    return result;
}

std::optional<std::string> matching_queue(const PrinterEndpoint &printer, size_t printer_count) {
    std::string listing = capture({"lpstat", "-v"});
    if (listing.empty()) return std::nullopt;
    std::istringstream lines(listing);
    std::string line;
    std::vector<std::string> usb_queues;
    std::vector<std::string> serial_matches;
    bool queue_has_serial = false;
    while (std::getline(lines, line)) {
        size_t separator = line.find(": ");
        if (separator == std::string::npos) continue;
        std::string prefix = line.substr(0, separator);
        std::string uri = line.substr(separator + 2);
        std::string queue = prefix.substr(prefix.find_last_of(" \t") + 1);
        if (uri.rfind("usb:", 0) != 0 && uri.rfind("hp:/usb/", 0) != 0 &&
            uri.rfind("hpfax:/usb/", 0) != 0) continue;
        usb_queues.push_back(queue);
        size_t serial_pos = uri.find("serial=");
        if (serial_pos != std::string::npos) queue_has_serial = true;
        if (!printer.serial.empty() && serial_pos != std::string::npos) {
            std::string serial = uri.substr(serial_pos + 7);
            serial = decoded(serial.substr(0, serial.find('&')));
            if (serial == printer.serial) serial_matches.push_back(queue);
        }
    }
    if (serial_matches.size() == 1) return serial_matches.front();
    if (serial_matches.empty() && !queue_has_serial && printer_count == 1 && usb_queues.size() == 1)
        return usb_queues.front();
    return std::nullopt;
}

bool print(const std::string &file, const std::string &queue, const PrinterEndpoint &endpoint) {
    std::cout << "USB printer " << std::hex << endpoint.vid << ':' << endpoint.pid << std::dec
              << ", interface: " << static_cast<int>(endpoint.interface_number)
              << ", Bulk OUT: 0x" << std::hex << static_cast<int>(endpoint.bulk_out)
              << std::dec << '\n';

    std::cout << "CUPS queue: " << queue << '\n';
    return run({"lp", "-d", queue, "--", file}) == 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && std::strcmp(argv[1], "--list-options") == 0)
        return run({"lpoptions", "-l"}) == 0 ? 0 : 1;
    bool show_printer = argc == 2 && std::strcmp(argv[1], "--show-printer") == 0;
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0]
                  << " <file> | --list-options | --show-printer\n";
        return 2;
    }

    const fs::path source = show_printer ? fs::path() : fs::path(argv[1]);
    if (!show_printer && !fs::is_regular_file(source)) {
        std::cerr << "File not found: " << source << '\n';
        return 2;
    }
    std::string extension = source.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char ch) { return std::tolower(ch); });
    if (!show_printer && extension != ".pdf" && extension != ".txt" &&
        extension != ".doc" && extension != ".docx") {
        std::cerr << "Supported formats: PDF, TXT, DOC, DOCX\n";
        return 2;
    }

    libusb_context *ctx = nullptr;
    int result = libusb_init(&ctx);
    if (result != 0) {
        std::cerr << "libusb_init: " << libusb_error_name(result) << '\n';
        return 1;
    }

    libusb_device **devices = nullptr;
    ssize_t count = libusb_get_device_list(ctx, &devices);
    if (count < 0) {
        std::cerr << "libusb_get_device_list: " << libusb_error_name(static_cast<int>(count)) << '\n';
        libusb_exit(ctx);
        return 1;
    }

    std::vector<PrinterEndpoint> printers;
    for (ssize_t i = 0; i < count; ++i) {
        libusb_device_descriptor device_desc{};
        if (libusb_get_device_descriptor(devices[i], &device_desc) != 0) continue;
        const uint16_t vid = device_desc.idVendor;
        const uint16_t pid = device_desc.idProduct;

        libusb_config_descriptor *config = nullptr;
        result = libusb_get_active_config_descriptor(devices[i], &config);
        if (result != 0) continue;
        bool found_on_device = false;
        for (int j = 0; j < config->bNumInterfaces && !found_on_device; ++j) {
            const libusb_interface &interface = config->interface[j];
            for (int k = 0; k < interface.num_altsetting && !found_on_device; ++k) {
                const libusb_interface_descriptor &desc = interface.altsetting[k];
                if (desc.bInterfaceClass != LIBUSB_CLASS_PRINTER || desc.bInterfaceSubClass != 1) continue;

                PrinterEndpoint candidate;
                candidate.vid = vid;
                candidate.pid = pid;
                candidate.interface_number = desc.bInterfaceNumber;
                candidate.alternate_setting = desc.bAlternateSetting;
                for (int n = 0; n < desc.bNumEndpoints; ++n) {
                    const libusb_endpoint_descriptor &endpoint = desc.endpoint[n];
                    if ((endpoint.bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) != LIBUSB_TRANSFER_TYPE_BULK) continue;
                    if (endpoint.bEndpointAddress & LIBUSB_ENDPOINT_IN)
                        candidate.bulk_in = endpoint.bEndpointAddress;
                    else
                        candidate.bulk_out = endpoint.bEndpointAddress;
                }
                if (candidate.bulk_out != 0) {
                    if (device_desc.iSerialNumber != 0) {
                        libusb_device_handle *handle = nullptr;
                        if (libusb_open(devices[i], &handle) == 0) {
                            unsigned char serial[256]{};
                            int length = libusb_get_string_descriptor_ascii(
                                handle, device_desc.iSerialNumber, serial, sizeof(serial));
                            if (length > 0) candidate.serial.assign(reinterpret_cast<char *>(serial), length);
                            libusb_close(handle);
                        }
                    }
                    printers.push_back(candidate);
                    found_on_device = true;
                }
            }
        }
        libusb_free_config_descriptor(config);
    }
    libusb_free_device_list(devices, 1);
    libusb_exit(ctx);

    if (printers.empty()) {
        std::cerr << "USB printer interface with Bulk OUT not found\n";
        return 1;
    }
    std::optional<std::string> queue;
    PrinterEndpoint printer;
    for (const auto &candidate : printers) {
        auto match = matching_queue(candidate, printers.size());
        if (!match) continue;
        if (queue) {
            std::cerr << "Multiple USB printers match CUPS queues; selection is ambiguous\n";
            return 1;
        }
        queue = match;
        printer = candidate;
    }
    if (!queue) {
        std::cerr << "Could not uniquely match a USB printer to a CUPS queue\n";
        return 1;
    }
    if (show_printer) {
        std::cout << "USB " << std::hex << printer.vid << ':' << printer.pid << std::dec
                  << ", serial: " << printer.serial << ", interface: "
                  << static_cast<int>(printer.interface_number) << ", Bulk OUT: 0x"
                  << std::hex << static_cast<int>(printer.bulk_out) << std::dec
                  << ", CUPS queue: " << *queue << '\n';
        return 0;
    }
    if (extension == ".doc" || extension == ".docx") {
        char temp[] = "/tmp/hp-m1132-XXXXXX";
        char *directory = mkdtemp(temp);
        if (!directory) {
            std::cerr << "mkdtemp: " << std::strerror(errno) << '\n';
            return 1;
        }
        fs::path converted = fs::path(directory) / source.filename();
        converted.replace_extension(".pdf");
        std::string profile = "-env:UserInstallation=file://" + (fs::path(directory) / "profile").string();
        int conversion = run({"libreoffice", profile,
                              "--headless", "--convert-to", "pdf:writer_pdf_Export",
                              "--outdir", directory, fs::absolute(source).string()});
        bool ok = conversion == 0 && fs::is_regular_file(converted) && print(converted.string(), *queue, printer);
        if (conversion != 0 || !fs::is_regular_file(converted))
            std::cerr << "Could not convert the document to PDF\n";
        fs::remove_all(directory);
        return ok ? 0 : 1;
    }
    return print(source.string(), *queue, printer) ? 0 : 1;
}
