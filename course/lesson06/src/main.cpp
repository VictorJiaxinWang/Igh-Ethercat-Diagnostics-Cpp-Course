#include "command_runner.h"
#include "master_parser.h"
#include "slave_parser.h"

#include <iostream>
#include <vector>

namespace
{

const char* alStateToString(AlState state)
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

}

int main()
{
    const CommandResult master_result =
        execCommand("ethercat master -m 0");

    if (master_result.exit_code != 0)
    {
        std::cerr
            << "ethercat master failed, exit code: "
            << master_result.exit_code
            << '\n';

        std::cerr << master_result.output;
        return 1;
    }

    MasterSnapshot master;

    if (!parseMasterOutput(
            master_result.output,
            master))
    {
        std::cerr
            << "Failed to parse master output\n";
        return 1;
    }

    const CommandResult slaves_result =
        execCommand("ethercat slaves -m 0");

    if (slaves_result.exit_code != 0)
    {
        std::cerr
            << "ethercat slaves failed, exit code: "
            << slaves_result.exit_code
            << '\n';

        std::cerr << slaves_result.output;
        return 1;
    }

    std::vector<SlaveSnapshot> slaves;

    if (!parseSlavesOutput(
            slaves_result.output,
            slaves))
    {
        std::cerr
            << "Failed to parse slaves output\n";
        return 1;
    }

    std::cout << "Master0\n";
    std::cout << "Phase  : " << master.phase << '\n';
    std::cout << "Active : "
              << (master.active ? "yes" : "no")
              << '\n';
    std::cout << "Link   : "
              << (master.link_up ? "UP" : "DOWN")
              << '\n';
    std::cout << "Slaves : "
              << master.slave_count
              << "\n\n";

    for (const SlaveSnapshot& slave : slaves)
    {
        std::cout
            << "Slave"
            << slave.position
            << " : "
            << alStateToString(slave.state);

        if (slave.has_error)
        {
            std::cout << " ERROR";
        }

        std::cout
            << "  "
            << slave.name
            << '\n';
    }

    return 0;
}
