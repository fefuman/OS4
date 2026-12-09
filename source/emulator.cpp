#include <iostream>
#include <string>
#include <random>
#include <csignal>
#include <chrono>
#include <thread>
#include "serial_port.h"

volatile std::sig_atomic_t working = 1;

void signal_handler(int) {
    working = 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: emulator <serial_port>\n";
        return 1;
    }

    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
    SerialPortHandle fd = open_serial_port(argv[1]);
    if (fd == SERIAL_PORT_INVALID) {
        return 1;
    }
    std::random_device rd;
    std::mt19937 generator(rd());
    std::uniform_real_distribution<double> distribution(15.0, 30.0);
    std::cout << "Emulator started on " << argv[1] << '\n';

    while (working) {
        double temperature = distribution(generator);
        std::string data = std::to_string(temperature) + "\n";
        if (!serial_write(fd, data)) {
            std::cerr << "Serial write failed\n";
            break;
        }
        std::cout << "Sent temperature: "
                  << temperature << '\n';

        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    close_serial_port(fd);
    std::cout << "Emulator stopped\n";

    return 0;
}