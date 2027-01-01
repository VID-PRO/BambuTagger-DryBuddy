#pragma once

#include <string>
#include <vector>

// Initialise the in-RAM event log (call once from setup()).
void logBegin();

// printf-style log to Serial and the recent-events ring buffer.
void logPrintf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

// Thread-safe copy of the recent log lines (oldest first).
std::vector<std::string> logSnapshot();
