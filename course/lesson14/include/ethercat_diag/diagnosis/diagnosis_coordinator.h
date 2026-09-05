#pragma once

#include "ethercat_diag/common/diag_types.h"
#include "ethercat_diag/detection/boundary_locator.h"
#include "ethercat_diag/diagnosis/active_diagnosis.h"

#include <optional>
#include <vector>

class DiagnosisCoordinator
{
public:
    explicit DiagnosisCoordinator(
        int master_index = 0);

    explicit DiagnosisCoordinator(
        ActiveDiagnosis diagnosis);

    std::optional<DiagResult> process(
        const std::optional<NetworkSnapshot>& previous,
        const NetworkSnapshot& current,
        const std::vector<FaultEvent>& events) const;

private:
    BoundaryLocator boundary_locator_;
    ActiveDiagnosis diagnosis_;
};
