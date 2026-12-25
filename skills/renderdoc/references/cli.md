# renderdoc-cli

The native CLI uses one capture and one command per invocation:

```text
renderdoc-cli <capture.rdc> <command> [options]
```

It opens the capture, runs the operation, then releases the session. Use MCP for repeated interactive queries and shader replacement experiments. The native executable has no persistent daemon. Run it without arguments to inspect the installed command list. Formats are command-specific; there is no universal `--json`, `--jsonl`, `--limit`, `-q`, or `--pass` flag.

## Independent queries

PowerShell examples use illustrative paths and event IDs; substitute observed values:

```powershell
renderdoc-cli './captures/frame.rdc' info
renderdoc-cli './captures/frame.rdc' events --filter Shadow
renderdoc-cli './captures/frame.rdc' draws --filter DrawIndexed
renderdoc-cli './captures/frame.rdc' pipeline -e 123
renderdoc-cli './captures/frame.rdc' bindings -e 123
renderdoc-cli './captures/frame.rdc' shader ps -e 123
renderdoc-cli './captures/frame.rdc' pass-stats
renderdoc-cli './captures/frame.rdc' pass-deps
renderdoc-cli './captures/frame.rdc' unused-targets
renderdoc-cli './captures/frame.rdc' counters --list
renderdoc-cli './captures/frame.rdc' counters --name Duration -e 123
renderdoc-cli './captures/frame.rdc' cbuffer --stage ps -e 123
renderdoc-cli './captures/frame.rdc' cbuffer --stage ps --index 0 -e 123
renderdoc-cli './captures/frame.rdc' pick-pixel 256 256 -e 123 --target 0
renderdoc-cli './captures/frame.rdc' debug pixel 256 256 -e 123
renderdoc-cli './captures/frame.rdc' tex-stats 456 -e 123 --mip 0 --slice 0
renderdoc-cli './captures/frame.rdc' usage 456
renderdoc-cli './captures/frame.rdc' mesh 123 --stage vs-out --format json -o './captures/analysis/mesh.json'
renderdoc-cli './captures/frame.rdc' export-rt 0 -o './captures/analysis' -e 123
```

`pipeline` and `bindings` return the same structured JSON as their MCP counterparts. First list constant-buffer blocks, then use a returned block `index` for a contents query; it is not the descriptor binding number. `export-rt -o` is an output directory, not a PNG filename. For a depth/UAV texture or a specific subresource use MCP `export_texture` with `layer`. CLI `tex-stats` takes a numeric texture ID and `--slice`. Discover the resource and its view at the event before picking a mip or slice. CLI resource arguments use the numeric form requested by the command; MCP normally uses `ResourceId::<number>` strings.

Mesh export supports post-transform `vs-out` and `gs-out`. Do not pass the Python CLI's VS-input position flags to this executable.

The CLI has no persistent build/replace/export transaction. Use [Shader edit and replay](shader-edit-replay.md) through MCP rather than passing a shader ID between invocations. Prefer MCP constant-buffer reads for full structured/nested values.

## Capture and regression

Capture is a top-level command without an input capture:

```powershell
renderdoc-cli capture './app/demo.exe' -w './app' -a '--scene test' -d 100 -o './captures/frame.rdc'
renderdoc-cli diff './captures/before.rdc' './captures/after.rdc' --draws
```

For framebuffer comparison use MCP when explicit independently matched event IDs or image output are required. Consult installed usage and parser for other CLI diff options instead of borrowing `rdc diff` flags.

## CI

```powershell
renderdoc-cli './captures/frame.rdc' assert-count draws --expect 10 --op ge
if ($LASTEXITCODE -ne 0) { throw 'Draw count assertion failed' }
renderdoc-cli './captures/frame.rdc' assert-pixel 123 256 256 --expect 1 0 0 1 --tolerance 0.01
if ($LASTEXITCODE -ne 0) { throw 'Pixel assertion failed' }
```

Four values after `--expect` are separate arguments, not one quoted string. Check every exit code and save relevant output. For pipeline state assertions choose a path from the actual query response and expected behavior, not a copied API-specific property name.
