# Fork integration validation — 2026-09-09

## Result

The local fork integrates the useful, nonduplicated rendering-analysis guidance from `renderdoc-gpu-debug` and rdc-cli v0.6.3/current reviewed master. The skill entrypoint is 45 lines and routes to seven task references. See [skill-integration.md](skill-integration.md) for provenance, the deduplication map, and deliberately excluded interfaces.

The native implementation now supplies richer fixed-function state and actual descriptor/resource bindings, preserves the selected event across explicit pipeline/binding queries, uses execution order and UAV read/write usage for conservative Pass dependencies, includes instance counts in triangle estimates, and shares scalar state-assertion behavior between MCP and CLI. Pass queries and snapshot exports were adapted to preserve correct event selection. The MCP handshake negotiates its supported protocol version when a newer client connects.

## Verification

| Check | Observed result |
|---|---|
| Release build | Visual Studio 2022 x64, RenderDoc v1.44 headers and runtime; succeeded |
| Complete CTest run | 197 discovered: 195 passed, 2 skipped, 0 failed; 114 unit and 83 integration entries |
| CI without RenderDoc | Fresh configure/build without `RENDERDOC_DIR`; all 98 unit tests passed |
| Skipped cases | `CaptureFrameTest.CaptureAndOpen` and `CaptureFrameTest.InvalidExePath`; no live application was supplied through `RENDERDOC_TEST_EXE` |
| Vulkan replay | Included `vkcube.rdc`; pipeline/binding native-oracle tests, Pass-event regressions, pixel/vertex debugging, snapshot export, diff and protocol tests executed |
| D3D12 replay | Three focused native-oracle tests passed using a separate local capture: fixed-function state, descriptor resources, explicit-event query/cursor restoration |
| Installed MCP | Initialization from a client requesting `2025-11-25` negotiated supported `2025-03-26`; enumerated 59 tools and completed the analysis/export smoke workflow |
| Installed capture workflow | Queried Passes, dependency candidates, statistics, pipeline/bindings and live PS constants; verified explicit-query cursor restoration; exercised passing/failing/missing-field assertions; exported an image and closed the capture |
| Native CLI | Packaged pipeline and bindings JSON; passing, mismatched and invalid-path assertions returned exit codes 0, 1 and 1 |
| Installer | 39 isolated assertions passed on both Windows PowerShell 5.1 and PowerShell 7.6.5; real package contents validated |
| Skill | Skill validator passed; eight Markdown files and nine installed files including interface metadata matched the source |

The expanded D3D11/OpenGL branches were compiled but were not validated with captures from those APIs. The two additional Pass regression tests require the Vulkan fixture's real color attachments and do not apply to every external capture. The focused D3D12 run covers the three applicable native-oracle tests. The external capture, its identifiers, images and raw outputs are not distributed with this repository, so that result cannot be independently reproduced from the repository alone. A successful replay is capture-specific evidence, not a claim that every graphics feature or performance scenario is validated.

The test harness also required repairs to expose previously hidden failures: replay-program markers for test executables, object-valued empty tool arguments, current response wrappers, and an on-object pixel coordinate for the cube's shader trace.

## Reproduce the public-fixture checks

Run from the repository root on Windows with Visual Studio 2022 and the RenderDoc version specified by `renderdoc-version.txt`. Substitute your source and runtime directories:

```powershell
cmake -S . -B build -DBUILD_TESTING=ON '-DRENDERDOC_DIR=<renderdoc-source>' '-DRENDERDOC_BUILD_DIR=<renderdoc-runtime>'
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
& ./scripts/test-install-codex.ps1
```

The integration tests use the public `tests/fixtures/vkcube.rdc` fixture. Live capture tests require an application specified by `RENDERDOC_TEST_EXE`; replay tests require a compatible graphics driver. Review skips explicitly instead of counting them as passes.

Keep private captures, replay output, configuration backups and machine-specific validation notes under the ignored `build/` directory. Default package output under `dist/` is also ignored. Installation details and backup paths are emitted locally by `install-codex.ps1`; they do not belong in published validation records.
