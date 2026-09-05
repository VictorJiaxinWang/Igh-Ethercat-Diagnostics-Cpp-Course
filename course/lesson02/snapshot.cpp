#include <cstdint>
#include <iostream>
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
    std::uint64_t timestamp_ms;
    int master_index;
    bool link_up;
    int slave_count;
    std::string phase;
};

struct SlaveSnapshot
{
    int position;
    int alias;
    bool online;
    AlState state;
    std::string name;
};

struct NetworkSnapshot
{
    MasterSnapshot master;
    std::vector<SlaveSnapshot> slaves;
};

std::string alStateToString(AlState state)
{
    switch (state)
    {
    case AlState::INIT:
        return "INIT";

    case AlState::PREOP:
        return "PREOP";

    case AlState::SAFEOP:
        return "SAFEOP";

    case AlState::OP:
        return "OP";

    case AlState::UNKNOWN:
        return "UNKNOWN";
    }

    return "UNKNOWN";
}

void printSnapshot(const NetworkSnapshot& snapshot)
{
    std::cout << "Master" << snapshot.master.master_index << '\n';
    std::cout << "Phase  : " << snapshot.master.phase << '\n';
    std::cout << "Link   : "
              << (snapshot.master.link_up ? "UP" : "DOWN")
              << '\n';
    std::cout << "Slaves : " << snapshot.master.slave_count << '\n';

    for (const SlaveSnapshot& slave : snapshot.slaves)
    {
        if (!slave.online)
        {
            std::cout << "Slave" << slave.position
                       << " : "
                       << "OFFLINE"
                       << " "
                       << slave.name
                       << '\n';
            continue;
        }

        std::cout << "Slave" << slave.position
                  << " : "
                  << alStateToString(slave.state)
                  << "  "
                  << slave.name
                  << '\n';
    }
}

int main()
{
    NetworkSnapshot snapshot;

    snapshot.master.timestamp_ms = 0;
    snapshot.master.master_index = 0;
    snapshot.master.link_up = true;
    snapshot.master.slave_count = 4;
    snapshot.master.phase = "Operation";

    snapshot.slaves.push_back(
        {0, 1000, true, AlState::OP, "IF1100"});

    snapshot.slaves.push_back(
        {1, 1000, true, AlState::OP, "Renesas RZ/T2"});

    snapshot.slaves.push_back(
        {2, 1000, true, AlState::OP, "Renesas RZ/T2"});

    snapshot.slaves.push_back(
        {3, 1000, false, AlState::OP, "Renesas RZ/T2"});

    printSnapshot(snapshot);

    return 0;
}