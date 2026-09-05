#include "ethercat_diag/diagnosis/diagnosis_coordinator.h"

#include <utility>

DiagnosisCoordinator::DiagnosisCoordinator(
    int master_index)
    : diagnosis_(master_index)
{
}

DiagnosisCoordinator::DiagnosisCoordinator(
    ActiveDiagnosis diagnosis)
    : diagnosis_(std::move(diagnosis))
{
}

std::optional<DiagResult> DiagnosisCoordinator::process(
    const std::optional<NetworkSnapshot>& previous,
    const NetworkSnapshot& current,
    const std::vector<FaultEvent>& events) const
{
    DiagResult result;
    FaultBoundary boundary;

    for (const FaultEvent& event: events)
    {
        if (event.type == EventType::SLAVE_LOST)
        {
            if (previous)
            {
                boundary = boundary_locator_.locate(*previous, current);
                result = diagnosis_.run(boundary);
            }
            else
            {
                result = diagnosis_.run(FaultBoundary{});
            }
            return result;
        }
    }

    return std::nullopt;
}
