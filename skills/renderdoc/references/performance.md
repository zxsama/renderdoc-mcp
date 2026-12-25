# GPU performance analysis

## Separate a lead from a measurement

Use `get_stats` and `get_pass_statistics` to identify many draws, large geometry counts, dispatches, or large resources. These establish workload structure; they do not measure GPU duration, cache traffic, occupancy, or a bottleneck. Triangle estimates also depend on primitive topology.

Call `list_counters` first. Select names and units actually returned, then `fetch_counters` with `counterNames` and optionally `eventId`. Name matching is a case-insensitive substring. `get_counter_summary` is a shortcut for duration candidates, but inspect names and units before ranking unlike counters or summing values. Unavailable counters are missing evidence, not zero cost.

For a measured candidate, inspect shaders, effective bindings, output dimensions, dispatch/draw size, and surrounding consumers. Explain why the measured work could be expensive under the captured conditions. A large allocation is not measured bandwidth; many triangles are not necessarily a bottleneck; an instruction-count change is not a timing result.

## Dependencies and unused outputs

Use `get_pass_deps` to understand what work feeds the output. `find_unused_targets` suggests writes without a detected path to visible output. Validate each candidate using `get_resource_usage` and its consumers before recommending removal.

Account for temporal history used in another frame, readback/export, side effects, offscreen outputs, resource aliasing/subresources, and incomplete Pass inference. Single-frame reachability cannot establish that these resources are globally unnecessary. Conservative dependencies can also retain work whose actual subresource result was overwritten.

## Compare an optimization

Match camera, scene, output resolution, quality settings, workload, GPU/driver and measurement method. Replay counters describe that replay; use a suitable runtime profiler if the question needs normal application frame time or CPU/GPU overlap. Keep observations and predicted improvements separate until measured.

Report counter and unit, event/Pass, captured conditions, evidence for the proposed mechanism, and what remains unmeasured. Avoid universal draw-count or texture-size thresholds. A wireframe view describes geometric structure, not quantified overdraw or bandwidth, and this fork does not expose an overlay command.
