#pragma once

#include "ethercat_diag/esc/esc_register_reader.h"
#include "ethercat_diag/infrastructure/igh_master_device.h"

#include <cstdint>

class IoctlEscRegisterReader
{
public:
    explicit IoctlEscRegisterReader(
        LinuxCalls calls = productionLinuxCalls());

    RegisterReadResult readU16(
        int master_index,
        int slave_position,
        std::uint16_t address) const;

private:
    LinuxCalls calls_;
};
