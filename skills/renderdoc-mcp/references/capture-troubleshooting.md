# Capture and replay troubleshooting

## Capture an application

`capture_frame` launches an executable, captures after a frame delay and opens the result. Parameters are `exePath`, optional `workingDir`, `cmdLine`, `delayFrames`, and `outputPath`. Supply the application's asset-relative working directory; the executable directory is only the default. Preserve launch arguments required for the user's scene/API.

Choose `delayFrames` according to actual startup/rendering behavior. Verify returned capture information and desired content, not just file existence. Capturing an existing application differs from launching a second instance; do not claim this launcher attaches to a running process.

## Diagnose from the actual failure

| Observation | Next useful check |
|---|---|
| File missing or cannot open | Absolute path, file accessibility, capture validity and full reported error |
| Replay/API unsupported | Capture API, runtime/GPU/driver compatibility and degraded status; another replay environment may be needed |
| Application exits or assets are missing | `workingDir`, `cmdLine`, application startup log and required files |
| No captured frame | Injection result, application lifetime, first rendered/presented frames, delay, and any competing capture layer |
| No session | `session_status`, then open the intended capture |
| Empty shader or unsupported debug operation | Actual event/stage binding, captured debug data and API/driver feature support |
| Export has no color target | Check depth-only, compute, copy and marker events; select a writer or export the known texture resource |

This native fork is not the Python `rdc-cli` runtime. Do not prescribe `rdc doctor`, Python-module environment variables, remote/split flags, Android setup or VFS commands as if this executable implements them. Inspect its installed binary/runtime and emitted errors.

If Vulkan capture reports a layer conflict, inspect actual registered manifests and versions. Do not hardcode a registry path from another machine or change unrelated registrations based only on a timeout. A no-present/headless workload may need explicit application capture boundaries; that is not evidence that RenderDoc universally cannot capture headless work.

Avoid blind retries while a prior replay/capture operation may still be running. Use returned completion/error information to choose a bounded retry after changing the diagnosed condition. Release sessions opened for the task; do not terminate unrelated RenderDoc or application processes to clear an analysis error.
