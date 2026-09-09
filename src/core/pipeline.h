#pragma once
#include "core/types.h"
#include <map>
#include <optional>

namespace renderdoc::core {

class Session;

// Event queries preserve Session::currentEventId() and restore the replay
// controller to it before returning. Use gotoEvent() for navigation.
PipelineState getPipelineState(const Session& session,
                                std::optional<uint32_t> eventId = std::nullopt);

std::map<ShaderStage, StageBindings> getBindings(
    const Session& session,
    std::optional<uint32_t> eventId = std::nullopt);

} // namespace renderdoc::core
