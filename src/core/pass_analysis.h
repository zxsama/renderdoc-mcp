#pragma once

#include "core/types.h"

enum class ResourceUsage : uint32_t;

namespace renderdoc::core {

class Session;

// Resource-level access classification shared by dependency and liveness analysis.
// RW usages must report both read and write.
bool isWriteUsage(::ResourceUsage usage);
bool isReadUsage(::ResourceUsage usage);

struct PassResourceUsage {
    ResourceId resourceId;
    uint32_t eventId;
    ::ResourceUsage usage;
};

// Pure production algorithm, also exercised without a replay controller.
// Edges represent potential whole-resource flow, not subresource/pixel provenance.
PassDependencyGraph buildPassDependencies(const std::vector<PassRange>& passes,
                                          const std::vector<PassResourceUsage>& usages);

// Triangle-list workload estimate, including instances; not GPU timing.
uint64_t estimateTriangles(uint32_t indexCount, uint32_t instanceCount);


/// Enumerate passes using hybrid resolution: marker-based passes plus
/// synthetic gap-fill for uncovered draw/dispatch events.
/// Each PassRange includes firstDrawEventId for safe pipeline state sampling.
std::vector<PassRange> enumeratePassRanges(const Session& session);

/// Query color and depth attachments for a pass identified by eventId.
/// eventId can be any event within a pass range.
PassAttachments getPassAttachments(const Session& session, uint32_t eventId);

/// Return per-pass aggregated statistics for the entire frame.
std::vector<PassStatistics> getPassStatistics(const Session& session);

/// Build inter-pass resource dependency DAG.
PassDependencyGraph getPassDependencies(const Session& session);

/// Detect render targets written but never consumed by visible output.
UnusedTargetResult findUnusedTargets(const Session& session);

} // namespace renderdoc::core
