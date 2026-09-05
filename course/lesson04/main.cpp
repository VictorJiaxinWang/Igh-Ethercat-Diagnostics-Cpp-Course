#include "command_runner.h"
#include "master_parser.h"

#include <iostream>

int main()
{
    const CommandResult command_result =
        execCommand("ethercat master -m 0");

    if (command_result.exit_code != 0)
    {
        std::cerr
            << "ethercat command failed, exit code: "
            << command_result.exit_code
            << '\n';

        std::cerr << command_result.output;
        return 1;
    }

    MasterSnapshot snapshot;

    if (!parseMasterOutput(
            command_result.output,
            snapshot))
    {
        std::cerr << "Failed to parse master output\n";
        return 1;
    }

    std::cout << "Phase  : " << snapshot.phase << '\n';
    std::cout << "Active : "
              << (snapshot.active ? "yes" : "no")
              << '\n';
    std::cout << "Link   : "
              << (snapshot.link_up ? "UP" : "DOWN")
              << '\n';
    std::cout << "Slaves : "
              << snapshot.slave_count
              << '\n';

    return 0;
}
