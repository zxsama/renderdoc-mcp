# Capture regression and assertions

## Compare matched rendering work

First match scene, camera, ViewRect, resolution, exposure and temporal history. Confirm that the resource exists and is valid in both frames. Missing data is a coverage gap. For the same surface, compare the earliest differing input or write before attributing the final color change to a later Pass.

Open the pair with `diff_open` using `captureA` and `captureB`. Read `diff_summary`, then the relevant `diff_draws`, `diff_stats`, or `diff_resources`. Alignment is a starting point: added work, repeated markers and changed resource allocation can invalidate a naive match.

Identify equivalent operations using marker path, order, shader role, output dimensions and resource role. Event IDs and resource IDs are local to each capture; the same integer is not proof of identity. Use `diff_pipeline` with the matched `marker`. For `diff_framebuffer`, pass matched `eidA` and `eidB` and the appropriate `target`; a default last event is not guaranteed to be the intended displayed output.

Inspect the optional `diffOutput` image and numeric comparison. Distinguish expected changes from time, jitter, stochastic sampling, animation or exposure from a regression. Close the pair with `diff_close` after the required evidence is saved.

`diff_pipeline` compares its legacy shader/attachment/viewport subset; it does not cover the expanded rasterizer, depth/stencil, blend, scissor or descriptor state. Zero changes does not establish complete pipeline equivalence. For these fields, save `get_pipeline_state` and `get_bindings` from each capture at independently matched events and compare them. If marker matching fails, use those matched events instead of treating the missing comparison as equality.

## Assertions

Choose assertions that express expected rendering behavior rather than duplicating implementation details.

| MCP tool | Useful parameters and meaning |
|---|---|
| `assert_pixel` | `eventId`, `x`, `y`, `expected` as four numeric RGBA values; `tolerance` is per channel; optional `target` |
| `assert_state` | `eventId`, `path` taken from actual pipeline JSON, `expected` as a string; supports dotted paths and array indices |
| `assert_count` | `what` from the schema, numeric `expected`, and `op` such as `eq` or `ge`; counts are independent of exploratory list limits |
| `assert_clean` | Choose the supported severity threshold; no recorded messages does not prove validation was enabled or every rendering result is correct |
| `assert_image` | `expectedPath`, `actualPath`, optional `threshold` and `diffOutputPath`; compare compatible PNG outputs |

Read the result's `pass` field and actual/expected data; successful MCP transport is not a passing assertion. Image `threshold` is a changed-pixel ratio percentage in this implementation, not a per-channel color tolerance. Check dimensions and intended color representation before interpreting it.

For automation, use the actual `renderdoc-cli` syntax and exit codes in [CLI](cli.md). Retain capture identity, matched events, thresholds, result payloads and useful diff images so a failed run can be reproduced.
