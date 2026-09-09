---
name: renderdoc-mcp
description: Analyze RenderDoc GPU captures, explain frame and resource flow, diagnose visual defects, inspect shaders and GPU counters, and compare rendering regressions. Use for .rdc files and GPU frame analysis, not browser or CSS rendering.
---

# RenderDoc MCP

Use the `renderdoc-mcp` MCP server for interactive analysis. For independent shell queries or CI, use `renderdoc-cli`; its syntax and lifetime differ from the former `rdc` executable.

## Start with the requested outcome

1. Check `session_status` before reusing a session. Open the requested file with `open_capture {"path":"D:/captures/frame.rdc"}`; this replaces the currently open capture.
2. Read `get_capture_info`, `get_log`, and enough of `list_passes` or `list_events` to locate the requested work. For a full walkthrough, also read `get_stats` and `get_pass_statistics`.
3. Select the reference below that matches the task. A targeted draw question does not require a full-frame audit.
4. Collect event, resource, numeric, and image evidence sufficient to answer the question. Close sessions opened for the task with `close_capture`, and diff sessions with `diff_close`, unless continued use was requested.

Zero draws does not imply an empty capture: inspect dispatch, clear, copy, and presentation actions. A zero-event capture or degraded replay limits what can be concluded.

## Read only the relevant procedure

| Task | Reference |
|---|---|
| Explain the frame, Pass inputs/outputs, or resource dependencies | [Frame analysis](references/frame-analysis.md) |
| Missing objects, wrong colors, shadows, a pixel, or a compute result | [Visual debugging](references/visual-debugging.md) |
| GPU time, bandwidth, expensive work, or unused outputs | [Performance](references/performance.md) |
| Test a shader change inside a replay | [Shader edit and replay](references/shader-edit-replay.md) |
| Compare captures or create rendering assertions | [Regression and CI](references/regression-ci.md) |
| Capture an application or diagnose capture/replay failures | [Capture and troubleshooting](references/capture-troubleshooting.md) |
| Use the command line instead of MCP | [CLI](references/cli.md) |

## Session and evidence rules

- Execute replay queries and mutations sequentially within one MCP session. The controller is shared; do not inspect different Passes concurrently in that session.
- Pass `eventId` explicitly where supported. An event-scoped pipeline/binding query is not navigation: call `goto_event` immediately before exports that use the current event.
- Select an actual writing draw/dispatch at the end of a stage to export its completed result. A first draw or end marker is not automatically the completed output.
- Use returned MCP resource strings such as `ResourceId::123`. Constant-buffer `index` means the block index from `list_cbuffers`, not a register/descriptor binding number.
- Start lists with keyword filters and modest `limit` values where supported. Start shader debugging with `mode="summary"`; request a full trace only for an unresolved calculation. Tool schemas are authoritative; do not invent shared flags or result fields.
- Inspect exported images. Pair PNG appearance with format, numeric values, and subresource information; PNG display is not proof of original HDR or depth values.
- Distinguish shader declarations from resolved bindings and actual constant values. Missing or unresolved data is not a confirmed null binding.
- Treat synthetic Passes, conservative resource dependencies, unused-target hints, and triangle/resource counts as analysis aids. GPU performance claims need available counter or timing evidence.
- Do not equate event IDs or resource IDs across captures. Match the rendering operation and resource role first.

## Deliver the answer

Lead with the finding, then the shortest supporting evidence chain: capture, Pass/event, resource and subresource, relevant value/state, and exported image when useful. Separate observed behavior from inferred cause and unsupported measurements. Continue obvious diagnostic steps without asking the user to choose among candidates that available evidence can resolve.
