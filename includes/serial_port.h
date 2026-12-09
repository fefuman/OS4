#ifndef SERIAL_PORT_H
#define SERIAL_PORT_H

#include <string>

#ifdef _WIN32
#include <windows.h>
using SerialPortHandle = HANDLE;
#define SERIAL_PORT_INVALID INVALID_HANDLE_VALUE
#else
using SerialPortHandle = int;
#define SERIAL_PORT_INVALID -1
#endif

SerialPortHandle open_serial_port(const std::string& port);
int serial_read_line(SerialPortHandle fd, std::string& line);
bool serial_write(SerialPortHandle fd, const std::string& data);
void close_serial_port(SerialPortHandle fd);

#endif
