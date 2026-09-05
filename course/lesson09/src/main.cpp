#include "ethercat_reader.h"
#include "monitor.h"
#include "event_detector.h"

#include <iostream>
#include <vector>
#include <csignal>

namespace
{

volatile std::sig_atomic_t stop_requested = 0;

void handleStopSignal(int)
{
    stop_requested = 1;
}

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

void printSnapshot(const NetworkSnapshot& snapshot)
{
    const MasterSnapshot& master = snapshot.master;
    const std::vector<SlaveSnapshot>& slaves = snapshot.slaves;

    std::cout << "=====================================" << '\n';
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
}

const char* eventTypeToString(EventType type)
{
    switch (type)
    {
    case EventType::MASTER_LINK_DOWN:
        return "MASTER_LINK_DOWN";

    case EventType::MASTER_LINK_UP:
        return "MASTER_LINK_UP";

    case EventType::SLAVE_COUNT_CHANGED:
        return "SLAVE_COUNT_CHANGED";

    case EventType::SLAVE_LOST:
        return "SLAVE_LOST";

    case EventType::SLAVE_STATE_CHANGED:
        return "SLAVE_STATE_CHANGED";
    }

    return "UNKNOWN_EVENT";
}

void printFaultEvent(const FaultEvent& event)
{
    std::cout
        << "[EVENT]"
        << " timestamp=" << event.timestamp_ms
        << " type=" << eventTypeToString(event.type);

    if (event.slave_position >= 0)
    {
        std::cout
            << " slave=" << event.slave_position;
    }

    std::cout
        << " old=" << event.old_value
        << " new=" << event.new_value
        << " description=\"" << event.description
        << "\"\n";
}

}

int main()
{
    if (std::signal(SIGINT, handleStopSignal) == SIG_ERR ||
    std::signal(SIGTERM, handleStopSignal) == SIG_ERR) 
    {
        std::cerr << "Failed to install signal handler\n";
        return 1;
    }

    EthercatReader reader;
    EventDetector detector;
    MonitorConfig config;
    config.master_index = 0;
    config.interval = std::chrono::milliseconds(1000);

    Monitor monitor(
        config,

        [&reader](int master_index,
                NetworkSnapshot& snapshot) {
            const bool success =
                reader.readSnapshot(master_index, snapshot);

            if (!success) {
                std::cerr
                    << "[WARN] Failed to read EtherCAT master "
                    << master_index << '\n';
            }

            return success;
        },

        [&detector](const NetworkSnapshot& snapshot)
        {
            printSnapshot(snapshot);

            const std::vector<FaultEvent> events =
                detector.process(snapshot);

            for (const FaultEvent& event : events)
            {
                printFaultEvent(event);
            }
        }
    );

    std::cout << "EtherCAT monitor started. Press Ctrl+C to stop.\n";

    const bool success = monitor.run([]() {
        return stop_requested == 0;
    });

    if (!success) {
        std::cerr << "Monitor configuration is invalid\n";
        return 1;
    }

    std::cout << "EtherCAT monitor stopped\n";

    return 0;
}
