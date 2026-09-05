#include "ethercat_diag/esc/al_status_decoder.h"

AlStatusInfo decodeAlStatus(std::uint16_t raw)
{
    AlStatusInfo status;

    status.raw = raw;

    const std::uint16_t state_bits =
        raw & 0x000F;

    switch (state_bits)
    {
    case 0x0001:
        status.state = AlState::Init;
        break;

    case 0x0002:
        status.state = AlState::PreOp;
        break;

    case 0x0003:
        status.state = AlState::Boot;
        break;

    case 0x0004:
        status.state = AlState::SafeOp;
        break;

    case 0x0008:
        status.state = AlState::Op;
        break;

    default:
        status.state = AlState::Unknown;
        break;
    }

    status.error_indication = ((status.raw & 0x10) != 0);
    status.explicit_device_id_loaded = ((status.raw & 0x20) != 0);
    status.warning_indication = ((status.raw & 0x40) != 0);

    return status;
}

std::string_view alStateName(AlState state)
{
    switch (state)
    {
    case AlState::Init:
        return "INIT";

    case AlState::PreOp:
        return "PREOP";

    case AlState::Boot:
        return "BOOT";

    case AlState::SafeOp:
        return "SAFEOP";

    case AlState::Op:
        return "OP";

    case AlState::Unknown:
    default:
        return "UNKNOWN";
    }
}