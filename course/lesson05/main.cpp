#include "command_runner.h"
#include "slave_parser.h"

#include <iostream>
#include <vector>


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

int main()
{
    const CommandResult command_result =
        execCommand("ethercat sl -m 0");

    if (command_result.exit_code != 0)
    {
        std::cerr
            << "ethercat command failed, exit code: "
            << command_result.exit_code
            << '\n';

        std::cerr << command_result.output;
        return 1;
    }

    std::vector<SlaveSnapshot> slaveSnapshots;

    if (!parseSlavesOutput(
            command_result.output,
            slaveSnapshots))
    {
        std::cerr << "Failed to parse master output\n";
        return 1;
    }

    for (std::size_t i = 0; i < slaveSnapshots.size(); i++)
    {
        std::cout << "----------------------------------------" << '\n';
        std::cout << "Slave " << slaveSnapshots[i].position << '\n';
        std::cout << "Alias is: " << slaveSnapshots[i].alias << '\t' 
                << "relative position is: " << slaveSnapshots[i].relative_position << '\n';
        std::cout << "AL State is: " << alStateToString(slaveSnapshots[i].state) << '\n'; 
        std::cout << "Name is: " << slaveSnapshots[i].name << '\n';
        std::cout << "----------------------------------------" << '\n';
    }

    return 0;
}
