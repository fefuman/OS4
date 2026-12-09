#include <iostream>
#include <string>
#include <random>
#include <csignal>
#include <chrono>
#include <thread>
#include "serial_port.h"

using namespace std;

volatile sig_atomic_t working = 1;

void signal_handler(int) {
    working = 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cerr << "Usage: emulator <serial_port>\n";
        return 1;
    }

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    SerialPortHandle fd = open_serial_port(argv[1]);
    if (fd == SERIAL_PORT_INVALID) {
        return 1;
    }
    random_device rd;
    mt19937 generator(rd());
    uniform_real_distribution<double> distribution(15.0, 30.0);
    cout << "Emulator started on " << argv[1] << '\n';

    while (working) {
        double temperature = distribution(generator);
        string data = to_string(temperature) + "\n";
        if (!serial_write(fd, data)) {
            cerr << "Serial write failed\n";
            break;
        }
        cout << "Sent temperature: " << temperature << '\n';

        this_thread::sleep_for(chrono::seconds(1));
    }

    close_serial_port(fd);
    cout << "Emulator stopped\n";

    return 0;
}