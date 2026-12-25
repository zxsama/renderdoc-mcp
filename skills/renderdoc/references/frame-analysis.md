# Frame and resource analysis

Use this procedure for an entire frame or a substantial rendering stage. For a single visual defect, start with [Visual debugging](visual-debugging.md).

## Establish structure

Read `get_capture_info`, `list_passes`, `get_pass_statistics`, and `get_log` sequentially. Use `get_stats` for geometric and resource-size candidates, not measured GPU cost. Inspect `list_events` for compute, copy, clear, resolve, and presentation work that a draw-only view can hide.

Use the EIDs returned by the event list. List counts can reflect the filter and limit, and event IDs can have gaps.

Retain returned Pass event ranges and whether each range is synthetic. Marker names describe application intent; synthetic groups derive from changes in outputs and actions. Neither alone proves an engine-level Pass boundary. Duplicate names need event ranges to disambiguate them.

For marker-based Passes use `get_pass_info` with its event ID. `get_pass_attachments` inspects the containing Pass's first draw/dispatch; use `get_pipeline_state` for an exact event's attachments. Inspect color/depth IDs, formats, and dimensions. Consult returned attachment fields; do not assume load/store operations are available on every API.

## Trace production and consumption

1. Request `get_pass_deps` for candidate inter-Pass edges.
2. For an important edge, use `get_resource_usage` with the returned resource ID and locate its producing and consuming events.
3. At those events inspect `get_pipeline_state`, `get_bindings`, and the relevant `get_shader` stage. Read actual constants through `list_cbuffers` followed by `get_cbuffer_contents` when the algorithm depends on them.
4. Include compute `cs` reads/writes, copies, resolves, and in-place updates. A Pass without color attachments can still produce essential depth, texture, or buffer results.

The dependency graph is conservative at resource granularity. It preserves possible earlier writers because resource usage does not prove complete mip/layer/pixel coverage, even for a clear or discard. Edges are not exact subresource, pixel, synchronization, or resource-version flow. Verify repeated writes, aliasing and operations outside inferred ranges before naming a precise producer. An absent edge is not proof of independence.

## Show stage results

Use an early representative draw/dispatch to explain the algorithm, then find the last relevant writer to show its completed result. Do not export the first draw and label it the whole Pass.

For a color output, execute `goto_event` for the selected writer, then `export_render_target` with the actual attachment slot. For depth, a UAV texture, a chosen mip, or an array layer, obtain its resource ID, navigate to the desired event, and call `export_texture` with `resourceId`, `mip`, and `layer`. For buffer outputs use `export_buffer` with byte `offset` and `size` to limit the read. A zero size requests the whole buffer. Decode using the verified stride and format. A marker or copy event may not expose a color attachment: export the known resource instead.

Inspect useful images and check numeric data when formats need interpretation. Record whether an image shows a partial stage, a completed stage, or eventual presentation output. The last draw's RT is not automatically the presented image.

## Build a readable explanation

Present a compact stage table: name/event range, inputs, operation and shader stage, outputs, and evidence. Link stage images and draw a resource-flow diagram when it clarifies dependencies. Explain transitions such as geometry to GBuffer, depth to lighting, or HDR lighting to display output. Connect to engine source when source and captured shader/parameters can be matched; label name-based inferences.
