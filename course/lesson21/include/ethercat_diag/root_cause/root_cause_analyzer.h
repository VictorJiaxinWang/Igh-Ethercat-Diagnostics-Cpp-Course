#pragma once

#include "ethercat_diag/root_cause/root_cause_report.h"

#include <vector>

class RootCauseAnalyzer
{
public:
    RootCauseReport analyze(
        const std::vector<DiagnosisEvidence>& evidence) const;
};
