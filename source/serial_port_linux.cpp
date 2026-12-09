#include "serial_port.h"
#include <iostream>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>

SerialPortHandle open_serial_port(const std::string& port) {
    int fd = open(port.c_str(), O_RDWR | O_NOCTTY);
    if (fd == -1) {
        std::cerr << "Cannot open port: " << port << '\n';
        return SERIAL_PORT_INVALID;
    }
    termios tty{};

    tcgetattr(fd, &tty);
    cfmakeraw(&tty);
    tcsetattr(fd, TCSANOW, &tty);

    return fd;
}

int serial_read_line(SerialPortHandle fd, std::string& line) {
    line.clear();

    char ch;

    while (read(fd, &ch, 1) > 0) {
        if (ch == '\n')
            return 1;
        if (ch != '\r')
            line += ch;
    }

    return -1;
}

bool serial_write(SerialPortHandle fd, const std::string& data) {
    size_t written = 0;

    while (written < data.size()) {
        ssize_t result = write(
            fd,
            data.c_str() + written,
            data.size() - written
        );

        if (result <= 0)
            return false;
        written += result;
    }

    tcdrain(fd);

    return true;
}

void close_serial_port(SerialPortHandle fd) {
    close(fd);
}