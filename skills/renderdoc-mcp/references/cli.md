# renderdoc-cli

The native CLI uses one capture and one command per invocation:

```text
renderdoc-cli <capture.rdc> <command> [options]
```

It opens the capture, runs the operation, then releases the session. Use MCP for repeated interactive queries and shader replacement experiments. The former `rdc open` / command / `rdc close` daemon lifecycle does not apply. Formats are command-specific; there is no universal `--json`, `--jsonl`, `--limit`, `-q`, or `--pass` flag.

## Independent queries

PowerShell examples use illustrative paths and event IDs; substitute observed values:

```powershell
renderdoc-cli 'D:/captures/frame.rdc' info
renderdoc-cli 'D:/captures/frame.rdc' events --filter Shadow
renderdoc-cli 'D:/captures/frame.rdc' draws --filter DrawIndexed
renderdoc-cli 'D:/captures/frame.rdc' pipeline -e 123
renderdoc-cli 'D:/captures/frame.rdc' bindings -e 123
renderdoc-cli 'D:/captures/frame.rdc' shader ps -e 123
renderdoc-cli 'D:/captures/frame.rdc' pass-stats
renderdoc-cli 'D:/captures/frame.rdc' pass-deps
renderdoc-cli 'D:/captures/frame.rdc' unused-targets
renderdoc-cli 'D:/captures/frame.rdc' counters --list
renderdoc-cli 'D:/captures/frame.rdc' counters --name Duration -e 123
renderdoc-cli 'D:/captures/frame.rdc' cbuffer --stage ps -e 123
renderdoc-cli 'D:/captures/frame.rdc' cbuffer --stage ps --index 0 -e 123
renderdoc-cli 'D:/captures/frame.rdc' pick-pixel 256 256 -e 123 --target 0
renderdoc-cli 'D:/captures/frame.rdc' debug pixel 256 256 -e 123
renderdoc-cli 'D:/captures/frame.rdc' export-rt 0 -o 'D:/captures/analysis' -e 123
```

`pipeline` and `bindings` return the same structured JSON as their MCP counterparts. First list constant-buffer blocks, then use a returned block `index` for a contents query; it is not the descriptor binding number. `export-rt -o` is an output directory, not a PNG filename. Use MCP `export_texture` for a specific depth/UAV texture, mip, or layer. CLI resource arguments use the numeric form requested by the command; MCP normally uses `ResourceId::<number>` strings.

The CLI has no persistent build/replace/export transaction. Use [Shader edit and replay](shader-edit-replay.md) through MCP rather than passing a shader ID between invocations. Prefer MCP constant-buffer reads for full structured/nested values.

## Capture and regression

Capture is a top-level command without an input capture:

```powershell
renderdoc-cli capture 'D:/app/demo.exe' -w 'D:/app' -a '--scene test' -d 100 -o 'D:/captures/frame.rdc'
renderdoc-cli diff 'D:/captures/before.rdc' 'D:/captures/after.rdc' --draws
```

For framebuffer comparison use MCP when explicit independently matched event IDs or image output are required. Consult installed usage and parser for other CLI diff options instead of borrowing `rdc diff` flags.

## CI

```powershell
renderdoc-cli 'D:/captures/frame.rdc' assert-count draws --expect 10 --op ge
if ($LASTEXITCODE -ne 0) { throw 'Draw count assertion failed' }
renderdoc-cli 'D:/captures/frame.rdc' assert-pixel 123 256 256 --expect 1 0 0 1 --tolerance 0.01
if ($LASTEXITCODE -ne 0) { throw 'Pixel assertion failed' }
```

Four values after `--expect` are separate arguments, not one quoted string. Check every exit code and save relevant output. For pipeline state assertions choose a path from the actual query response and expected behavior, not a copied API-specific property name.
