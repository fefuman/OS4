#ifndef COMMON_H
#define COMMON_H

#include <cstdio>
#include <cstddef>
#include <ctime>
#include <string>

struct LogFile {
    FILE* file = nullptr;
    size_t oldest = 0;
};

std::string make_record(std::time_t timestamp, double temperature);

int load_file(LogFile& log, const char* filename, int max_lines);
void write_log(LogFile& log, double temperature);
void reorder_file(LogFile& log, int count, int max_lines);

#endif