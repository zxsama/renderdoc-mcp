# RenderDoc skill integration

## Sources reviewed

This integration reorganizes the fork's existing analysis skill and rewrites selected workflow knowledge against its native MCP/CLI implementation. It does not copy the other tools' complete command manuals or imply executable compatibility.

- [JiaboLi-GitHub/renderdoc-mcp](https://github.com/JiaboLi-GitHub/renderdoc-mcp): existing `skills/renderdoc-mcp/SKILL.md`, native tool registrations and implementations are the baseline and authority for callable behavior.
- [rudybear/renderdoc-skill](https://github.com/rudybear/renderdoc-skill): locally installed `renderdoc-gpu-debug/SKILL.md` and `references/debugging-recipes.md`, reviewed 2026-09-09. The local copy has no recorded commit provenance; do not present it as a pinned latest upstream revision.
- [BANANASJIM/rdc-cli](https://github.com/BANANASJIM/rdc-cli): latest release verified during integration as **v0.6.3**, peeled commit `420c568a15205e120e62a6fb90d223c7c2ada4c5`; the source snapshot actually consulted is master `ae559ee015e63ff0785d232c0dd35df60db14acb`, including `src/rdc/_skills/SKILL.md`. Release and master are distinct references. Upstream license: MIT, copyright (c) 2024 BANANASJIM.

Workflow prose here is newly written and command examples target this fork. Preserve source attribution and upstream license notices with distributed adaptations; do not infer that the fork owns upstream source text.

## Value and deduplication map

| Prior material | Integrated value | Location |
|---|---|---|
| Existing Frame Walkthrough plus rdc-cli Pass analysis | Synthetic Pass interpretation, resource producer/consumer verification, completed-stage export | `skills/renderdoc-mcp/references/frame-analysis.md` |
| GPU-debug recipes | Image and numeric evidence, missing object/color/shadow branches, clip/depth interpretation | `skills/renderdoc-mcp/references/visual-debugging.md` |
| rdc-cli constants and debugging | Actual cbuffer block values, summary before trace, compute invocation coordinates | `skills/renderdoc-mcp/references/visual-debugging.md` |
| Counter and unused-target workflows | Measured duration versus structural hints, reachability limits | `skills/renderdoc-mcp/references/performance.md` |
| Shared shader edit/replay guidance | Same-session lifetime, global replacement scope, restoration and visual verification | `skills/renderdoc-mcp/references/shader-edit-replay.md` |
| Shared diff and CI workflows | Cross-capture semantic alignment, true assertion results and appropriate tolerances | `skills/renderdoc-mcp/references/regression-ci.md` |
| Session/capture troubleshooting | Working directory, startup delay, observed failure diagnosis and cleanup | `skills/renderdoc-mcp/references/capture-troubleshooting.md` |
| rdc-cli shell composition | Re-expressed native one-shot queries and CI exit handling | `skills/renderdoc-mcp/references/cli.md` |

The entrypoint retains shared constraints and task routing; each reference contains its mode's details. Existing interface metadata and automatic discovery remain enabled. Tool schemas stay in source rather than being duplicated as a second exhaustive manual.

## Deliberately not migrated

- Python daemon/session protocol, VFS, remote replay/split client, Android setup and capture, ADB recipes, doctor/setup commands, universal output flags, and RenderDoc overlays. These are separate rdc-cli capabilities, not native fork interfaces.
- Machine-specific paths, Vulkan registry entries, application-specific startup scripts, and project-specific default marker names.
- Unverified expected JSON from older recipes; properties and enum values must match actual native responses.
- Universal performance thresholds, wireframe-as-overdraw claims, source/IR count-as-time claims, and automatic shadow bias prescriptions.
- Cross-process shader-edit chains. Native CLI lifetime makes a built shader unavailable to the next invocation; the supported interactive workflow uses MCP.

Corrections include sequential shared-session queries, explicit navigation before export, last-writer rather than first-draw stage images, compute/depth-only paths, original/HDR values versus PNG display, and capture-local IDs. Dependency guidance explicitly describes conservative resource-level edges, not precise subresource or pixel dataflow. Native functionality and tests are maintained separately; prose alone does not establish runtime support.
