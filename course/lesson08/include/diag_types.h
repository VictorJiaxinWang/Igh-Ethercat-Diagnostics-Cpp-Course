#pragma once

#include <cstdint>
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

struct MasterSnapshot
{
    std::string phase;
    bool active{};
    bool link_up{};
    int slave_count{};

    std::uint64_t timestamp_ms{};
    int master_index{};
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

struct NetworkSnapshot
{
    MasterSnapshot master;
    std::vector<SlaveSnapshot> slaves;
};
