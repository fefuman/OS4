#include "serial_port.h"
#include <iostream>
#include <windows.h>

SerialPortHandle open_serial_port(const std::string& port) {
    std::string port_name = port;

    if (port_name.rfind("\\\\.\\", 0) != 0)
        port_name = "\\\\.\\" + port_name;

    HANDLE handle = CreateFileA(
        port_name.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr
    );

    if (handle == INVALID_HANDLE_VALUE) {
        std::cerr << "Cannot open port: " << port << '\n';
        return SERIAL_PORT_INVALID;
    }

    DCB settings{};
    settings.DCBlength = sizeof(DCB);

    if (!GetCommState(handle, &settings)) {
        std::cerr << "GetCommState failed\n";
        CloseHandle(handle);
        return SERIAL_PORT_INVALID;
    }

    settings.BaudRate = CBR_115200;
    settings.ByteSize = 8;
    settings.Parity = NOPARITY;
    settings.StopBits = ONESTOPBIT;
    settings.fBinary = TRUE;
    settings.fParity = FALSE;
    settings.fOutxCtsFlow = FALSE;
    settings.fOutxDsrFlow = FALSE;
    settings.fDtrControl = DTR_CONTROL_DISABLE;
    settings.fRtsControl = RTS_CONTROL_DISABLE;
    settings.fOutX = FALSE;
    settings.fInX = FALSE;

    if (!SetCommState(handle, &settings)) {
        std::cerr << "SetCommState failed\n";
        CloseHandle(handle);
        return SERIAL_PORT_INVALID;
    }

    if (!SetupComm(handle, 4096, 4096)) {
        std::cerr << "SetupComm failed\n";
        CloseHandle(handle);
        return SERIAL_PORT_INVALID;
    }

    COMMTIMEOUTS timeouts{};
    timeouts.ReadTotalTimeoutConstant = 1000;

    if (!SetCommTimeouts(handle, &timeouts)) {
        std::cerr << "SetCommTimeouts failed\n";
        CloseHandle(handle);
        return SERIAL_PORT_INVALID;
    }

    return handle;
}

int serial_read_line(SerialPortHandle fd, std::string& line) {
    char ch;
    DWORD bytes_read;

    while (true) {
        if (!ReadFile(fd, &ch, 1, &bytes_read, nullptr)) {
            return -1;
        }

        if (bytes_read == 0) {
            return 0;
        }

        if (ch == '\n') {
            return 1;
        }

        if (ch != '\r') {
            line += ch;
        }
    }
}

bool serial_write(SerialPortHandle fd, const std::string& data) {
    size_t written = 0;

    while (written < data.size()) {
        DWORD bytes_written = 0;

        if (!WriteFile(
            fd,
            data.c_str() + written,
            static_cast<DWORD>(data.size() - written),
            &bytes_written,
            nullptr
        )) {
            return false;
        }

        if (bytes_written == 0) {
            return false;
        }

        written += bytes_written;
    }

    return FlushFileBuffers(fd);
}

void close_serial_port(SerialPortHandle fd) {
    CloseHandle(fd);
}