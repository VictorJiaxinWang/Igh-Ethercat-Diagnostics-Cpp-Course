#pragma once

#include "al_status_code_decoder.h"
#include "al_status_decoder.h"
#include "dl_status_decoder.h"

#include <optional>
#include <string>

std::string formatDlStatus(const DlStatusInfo& status);
std::string formatAlStatus(const AlStatusInfo& status);
std::string formatAlStatusCode(
    const AlStatusCodeInfo& code,
    const std::optional<AlStatusInfo>& al_status
);
