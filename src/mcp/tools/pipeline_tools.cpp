#include "mcp/tools/tools.h"
#include "mcp/tool_registry.h"
#include "mcp/serialization.h"
#include "core/session.h"
#include "core/pipeline.h"
#include "core/errors.h"
#include <limits>

namespace renderdoc::mcp::tools {

namespace {
std::optional<uint32_t> queryEventId(const nlohmann::json& args) {
    if (!args.contains("eventId")) return std::nullopt;
    const auto& value = args["eventId"];
    if (!value.is_number_integer() ||
        (value.is_number_integer() && !value.is_number_unsigned() && value.get<int64_t>() <= 0) ||
        value.get<uint64_t>() == 0 || value.get<uint64_t>() > std::numeric_limits<uint32_t>::max())
        throw core::CoreError(core::CoreError::Code::InvalidEventId,
                             "eventId must be an integer between 1 and 4294967295.");
    return value.get<uint32_t>();
}
} // namespace

void registerPipelineTools(ToolRegistry& registry) {

    // ── get_pipeline_state ────────────────────────────────────────────────────
    registry.registerTool({
        "get_pipeline_state",
        "Get the graphics pipeline state at the current or specified event. "
        "Returns shaders, targets with actual slots, topology, rasterizer, depth/stencil, blend, and scissors. "
        "Unavailable state is null. Preserves the current event; use goto_event to navigate.",
        {{"type", "object"},
         {"properties", {
             {"eventId", {{"type", "integer"}, {"minimum", 1}, {"maximum", 4294967295ULL}, {"description", "Event ID to inspect (uses current if omitted)"}}}
         }}},
        [](mcp::ToolContext& ctx, const nlohmann::json& args) -> nlohmann::json {
            auto& session = ctx.session;
            auto eventId = queryEventId(args);

            auto state = core::getPipelineState(session, eventId);
            return to_json(state);
        }
    });

    // ── get_bindings ──────────────────────────────────────────────────────────
    registry.registerTool({
        "get_bindings",
        "Get descriptor/resource bindings for all shader stages at the current or specified event. "
        "Combines reflection with actual descriptors, array elements, resources, byte/view ranges, and samplers. "
        "staticallyUnused=false does not prove GPU access. Preserves the current event.",
        {{"type", "object"},
         {"properties", {
             {"eventId", {{"type", "integer"}, {"minimum", 1}, {"maximum", 4294967295ULL}, {"description", "Event ID (uses current if omitted)"}}}
         }}},
        [](mcp::ToolContext& ctx, const nlohmann::json& args) -> nlohmann::json {
            auto& session = ctx.session;
            auto eventId = queryEventId(args);

            auto bindings = core::getBindings(session, eventId);

            nlohmann::json result;
            result["api"] = graphicsApiToString(session.status().api);
            result["eventId"] = eventId.has_value() ? *eventId : session.currentEventId();

            nlohmann::json stages = nlohmann::json::object();
            for (const auto& [stage, sb] : bindings) {
                stages[shaderStageToString(stage)] = to_json(sb);
            }
            result["stages"] = stages;
            return result;
        }
    });

}

} // namespace renderdoc::mcp::tools
