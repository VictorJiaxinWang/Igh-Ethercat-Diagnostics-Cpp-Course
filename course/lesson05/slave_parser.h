#pragma once

#include <string>
#include <vector>

enum class AlState
{
    INIT,
    PREOP,
    SAFEOP,
    OP,
    UNKNOWN
};

struct SlaveSnapshot
{
    int position;
    int alias;
    int relative_position;
    AlState state;
    bool has_error;
    bool online;
    std::string name;
};

bool parseSlavesOutput(const std::string& output, 
    std::vector<SlaveSnapshot>& slaves);