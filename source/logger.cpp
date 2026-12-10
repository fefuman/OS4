#include <iostream>
#include <string>
#include <ctime>
#include <csignal>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <chrono>
#include <vector>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include "common.h"
#include "serial_port.h"

using namespace std;

volatile sig_atomic_t working = 1;

const char* LOG_FILES[3] = {
    "log1.txt",
    "log2.txt",
    "log3.txt"
};

const int RETENTION_SECONDS = 60;
const int MAX_LINES[3] = {
    RETENTION_SECONDS / PERIODS[0] + 1,
    10,
    10
};
const int PERIODS[3] = {2, 10, 30};
const int RECORD_SIZE = 35;

void signal_handler(int) {
    working = 0;
}

string make_record(time_t timestamp, double temperature) {
    tm time{};

#ifdef _WIN32
    localtime_s(&time, &timestamp);
#else
    localtime_r(&timestamp, &time);
#endif

    char record[RECORD_SIZE + 1];

    strftime(record, 20, "%Y-%m-%d %H:%M:%S", &time);
    snprintf(record + 19, sizeof(record) - 19, " | %12.2f\n", temperature);

    return record;
}

time_t get_record_time(const char* record) {
    tm time{};
    time.tm_isdst = -1;

    istringstream input(string(record, 19));
    input >> get_time(&time, "%Y-%m-%d %H:%M:%S");

    if (input.fail()) {
        return -1;
    }

    return mktime(&time);
}

int load_file(LogFile& log, const char* filename, int max_lines) {
    log.file = fopen(filename, "r+b");
    if (!log.file) {
        log.file = fopen(filename, "w+b");
        log.oldest = 0;
        return 0;
    }
    char record[RECORD_SIZE + 1];
    int count = 0;
    int oldest_index = 0;

    time_t oldest_time = 0;

    while (fgets(record, sizeof(record), log.file)) {
        time_t timestamp = get_record_time(record);
        if (strlen(record) != RECORD_SIZE || record[RECORD_SIZE - 1] != '\n' || timestamp == -1) {
            fclose(log.file);
            log.file = fopen(filename, "w+b");
            log.oldest = 0;
            return 0;
        }
        if (count == 0 || timestamp < oldest_time) {
            oldest_time = timestamp;
            oldest_index = count;
        }
        count++;
    }

    if (count > max_lines) {
        fclose(log.file);
        log.file = fopen(filename, "w+b");
        log.oldest = 0;
        return 0;
    }
    if (count < max_lines) {
        log.oldest = count;
        fseek(log.file, 0, SEEK_CUR);
        return count;
    }

    rewind(log.file);

    for (int i = 0; i < oldest_index; i++)
        fgets(record, sizeof(record), log.file);
    

    log.oldest = oldest_index;

    fseek(log.file, 0, SEEK_CUR);

    return count;
}

void write_log(LogFile& log, double temperature) {
    string record = make_record(time(nullptr), temperature);

    fseek(log.file, 0, SEEK_CUR);
    fprintf(log.file, "%s", record.c_str());
    fflush(log.file);
}

void reorder_file(LogFile& log, int count, int max_lines) {
    if (count < max_lines || log.oldest == 0)
        return;
        
    size_t first_size = (max_lines - log.oldest) * RECORD_SIZE;
    size_t second_size = log.oldest * RECORD_SIZE;

    vector<char> first(first_size);
    vector<char> second(second_size);

    fseek(
        log.file,
        log.oldest * RECORD_SIZE,
        SEEK_SET
    );

    fread(first.data(), 1, first_size, log.file);
    rewind(log.file);
    fread(second.data(), 1, second_size, log.file);
    rewind(log.file);

    fwrite(first.data(), 1, first_size, log.file);
    fwrite(second.data(), 1, second_size, log.file);

    fflush(log.file);

    log.oldest = 0;
}

bool expire_records(LogFile& log, const char* filename, int& count,
                    int capacity, std::time_t now) {
    if (count == 0) {
        return true;
    }

    const size_t next = log.oldest;
    const size_t first = count == capacity ? next : 0;
    std::string retained;
    char record[RECORD_SIZE + 1]{};

    for (int i = 0; i < count; ++i) {
        const size_t index = (first + i) % count;

        if (std::fseek(log.file, index * RECORD_SIZE, SEEK_SET) != 0 ||
            std::fread(record, 1, RECORD_SIZE, log.file) != RECORD_SIZE) {
            return false;
        }

        if (std::difftime(now, get_record_time(record)) < RETENTION_SECONDS) {
            retained.append(record, RECORD_SIZE);
        }
    }

    if (retained.size() == count * RECORD_SIZE) {
        return std::fseek(log.file, next * RECORD_SIZE, SEEK_SET) == 0;
    }

    rewind(log.file);
    if (std::fwrite(retained.data(), 1, retained.size(), log.file) != retained.size()) {
        return false;
    }

    const int close_result = std::fclose(log.file);
    log.file = nullptr;
    if (close_result != 0) {
        return false;
    }

    std::error_code error;
    std::filesystem::resize_file(filename, retained.size(), error);
    if (error) {
        return false;
    }

    log.file = std::fopen(filename, "r+b");
    count = static_cast<int>(retained.size() / RECORD_SIZE);
    log.oldest = count;

    return log.file && std::fseek(log.file, 0, SEEK_END) == 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cerr << "Usage: logger <serial_port>\n";
        return 1;
    }

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    SerialPortHandle fd = open_serial_port(argv[1]);
    if (fd == SERIAL_PORT_INVALID)
        return 1;
    LogFile logs[3];
    int log_sizes[3];

    for (int i = 0; i < 3; i++)
        log_sizes[i] = load_file(logs[i], LOG_FILES[i], MAX_LINES[i]);

    if (!logs[0].file || !logs[1].file || !logs[2].file) {
        cerr << "Cannot open log files\n";
        return 1;
    }

    double sums[3] = {};
    int counts[3] = {};

    using Clock = chrono::steady_clock;

    Clock::time_point start[3] = {
        Clock::now(),
        Clock::now(),
        Clock::now()
    };

    cout << "Logger started on " << argv[1] << '\n';

    

    std::string line;
    auto next_cleanup = Clock::now();
    int exit_code = 0;

    while (working) {
        if (Clock::now() >= next_cleanup) {
            const auto now = std::time(nullptr);

            for (int i = 0; i < 3; ++i) {
                if (!expire_records(logs[i], LOG_FILES[i], log_sizes[i],
                                    MAX_LINES[i], now)) {
                    std::cerr << "Cannot expire records in " << LOG_FILES[i] << '\n';
                    exit_code = 1;
                    break;
                }
            }

            if (exit_code != 0) {
                break;
            }

            next_cleanup = Clock::now() + std::chrono::seconds(1);
        }

        const int result = serial_read_line(fd, line);
        if (result == 0) {
            continue;
        }
        if (result == -1 || !working) {
            break;
        }

        char* end = nullptr;
        double temperature = std::strtod(line.c_str(), &end);

        if (end == line.c_str() ||
            *end != '\0' ||
            !std::isfinite(temperature)) {
            line.clear();
            continue;
        }
        line.clear();

        for (int i = 0; i < 3; i++) {
            sums[i] += temperature;
            counts[i]++;
        }

        Clock::time_point current = Clock::now();

        for (int i = 0; i < 3; i++) {
            if (current - start[i] >= std::chrono::seconds(PERIODS[i])) {
                if (counts[i] > 0) {
                    write_log(logs[i], sums[i] / counts[i]);

                    log_sizes[i] = std::min(log_sizes[i] + 1, MAX_LINES[i]);
                    logs[i].oldest = (logs[i].oldest + 1) % MAX_LINES[i];

                    if (log_sizes[i] == MAX_LINES[i] && logs[i].oldest == 0) {
                        rewind(logs[i].file);
                    }
                }

                sums[i] = 0;
                counts[i] = 0;
                start[i] = current;
            }
        }
    }

    for (int i = 0; i < 3; i++) {
        if (logs[i].file) {
            if (exit_code == 0) {
                reorder_file(logs[i], log_sizes[i], MAX_LINES[i]);
            }
            std::fclose(logs[i].file);
        }
    }

    std::cout << "Logger stopped\n";
    close_serial_port(fd);

    return exit_code;
}