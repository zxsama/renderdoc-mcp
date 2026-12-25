# Visual and shader diagnosis

## Establish the failing output

Identify the target, dimensions, mip/layer and event before tracing a pixel. Navigate with `goto_event`, export the output, and inspect the image. Map a screenshot pixel center through the source ViewRect to the target ViewRect. Account for viewport origin, letterboxing, scaling and upsampling. For different camera poses, match the same surface using UV, depth or reprojection before comparing pixel values.

For color attachments, `pick_pixel` and `pixel_history` take `x`, `y`, optional `eventId`, and `targetIndex`. History is bounded by the selected event. Compare shader output, pre/post modification values, and rejection information before selecting the contributing draw. Empty history can mean a wrong target/event/coordinate or unsupported replay behavior; it does not by itself prove no work occurred.

Keep the value before a fragment, its shader output, the value after blending and the final event value separate. A successful trace can describe a rejected or overwritten fragment. Confirm the contributing primitive using history and the effective depth, stencil, coverage and blend state.

At the selected event inspect `get_pipeline_state`, `get_bindings`, and shader reflection. Use `list_cbuffers {"eventId":123,"stage":"ps"}`, then `get_cbuffer_contents {"eventId":123,"stage":"ps","index":0}` with a returned block index. Reflection describes the interface; constants and resolved descriptors establish effective inputs.

The current `pick_pixel` and `pixel_history` sample mip 0 / slice 0 and reject MSAA targets. If the bound attachment view selects another mip or slice, do not interpret these values as that view's pixel. Check the attachment's `firstMip` and `firstSlice` where available. Use `export_texture` with `mip`/`layer` and `get_texture_stats` with `mip`/`slice` for the selected subresource and report that this pixel-history path cannot validate it.

## Choose a diagnostic branch

| Symptom | Evidence to inspect |
|---|---|
| Missing object or black output | Draw/instance counts; viewport/scissor; culling and winding; depth/stencil rejection; color write mask and blending; vertex output; downstream output/presentation |
| Wrong color or texture | Bound resource and view, mip/layer, sampler, sRGB/linear format, constant values, shader output versus blending and later color transforms |
| Shadow defect | Depth producer, last shadow-map writer, light-space constants, comparison sampler, depth convention, sampling kernel, receiver transform and effective bias |
| Compute output defect | Dispatch event and `cs` shader, input descriptors/constants, UAV outputs, workgroup/local coordinates and later consumers |

Read fields from the actual tool response. If a state or descriptor remains unresolved, state that limitation instead of guessing a value or substituting a reflection declaration for a live binding.

## Pixel, vertex, and compute traces

Start `debug_pixel` or `debug_vertex` with `mode="summary"`. If inputs are correct but a calculation remains unexplained, request `mode="trace"` for that invocation. Retain primitive/instance/index selection when invocations overlap. Vertex position is clip-space output; account for division by w and the API's clip/depth convention before calling it off-screen.

For geometry, verify the input layout, actual vertex/index buffer, offsets, stride, format and instance. Use `export_mesh` with `eventId` and stage `vs-out` or `gs-out` to inspect transformed geometry. A post-transform mesh does not establish how the vertex buffer was decoded.

For compute use `debug_thread` with `eventId`, `groupX`, `groupY`, `groupZ`, `threadX`, `threadY`, `threadZ`, and `mode`. Group coordinates and local thread coordinates are distinct. Follow UAV results through resource usage to a later visible consumer rather than expecting a color RT on the dispatch.

`get_shader` supports `mode="disasm"` and `mode="reflect"`; it does not promise original high-level source. `search_shaders` uses a case-insensitive substring with optional `stage` and `limit`. Do not pass regex syntax or request a nonexistent source/line-dump mode.

## Depth and HDR interpretation

Locate a shadow/depth texture through attachments or resolved bindings, then `goto_event` and `export_texture`; the color-attachment pixel tools are not arbitrary depth/UAV samplers. Use `get_texture_stats` for the selected resource, `eventId`, `mip` and `slice`. Inspect typed values and format before interpreting the PNG. A dark depth preview can represent a narrow valid range; a shadow map need not occupy all of [0,1]. Reversed-Z and comparison direction change how bias should be interpreted.

Use observed shadow-map coverage, receiver coordinates, comparison results and bias to distinguish acne, detached shadows, and missing sampling. These symptoms suggest hypotheses, not automatic parameter edits. An all-black PNG does not prove an HDR texture contains zero, and min/max alone does not prove every value is finite.

If a replay-only shader experiment will resolve the hypothesis, use [Shader edit and replay](shader-edit-replay.md). Preserve the original image/value and verify the changed output before drawing a conclusion.
