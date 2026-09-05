#pragma once

#include <cstdint>
#include <string_view>

enum class AlState : std::uint8_t
{
    Unknown = 0,
    Init = 1,
    PreOp = 2,
    Boot = 3,
    SafeOp = 4,
    Op = 8
};

struct AlStatusInfo
{
    std::uint16_t raw{};
    AlState state{AlState::Unknown};
    bool error_indication{false};
    bool explicit_device_id_loaded{false};
    bool warning_indication{false};
};

AlStatusInfo decodeAlStatus(std::uint16_t raw);
std::string_view alStateName(AlState state);

