<p align="center">
  <img src="docs/logo.png" alt="renderdoc-mcp" width="400"><br>
  <b>AI-native GPU frame debugging for RenderDoc</b><br><br>
  <a href="https://github.com/JiaboLi-GitHub/renderdoc-mcp/actions/workflows/release.yml"><img src="https://github.com/JiaboLi-GitHub/renderdoc-mcp/actions/workflows/release.yml/badge.svg" alt="Release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="License: MIT"></a><br>
  <a href="https://oosmetrics.com/repo/JiaboLi-GitHub/renderdoc-mcp"><img src="https://api.oosmetrics.com/api/v1/badge/achievement/5ab44894-4c44-4fee-903d-9dd6f86d2d46.svg" alt="oosmetrics: Top 3 in Graphics by acceleration"></a>
  <a href="https://oosmetrics.com/repo/JiaboLi-GitHub/renderdoc-mcp"><img src="https://api.oosmetrics.com/api/v1/badge/achievement/90a5455c-2c8f-43c3-868d-61c5b0811f78.svg" alt="oosmetrics: Top 6 in Backend by acceleration"></a><br>
  <b>English</b> | <a href="README-CN.md">简体中文</a>
</p>

---

renderdoc-mcp is an MCP server and CLI that wraps the RenderDoc replay API into structured tools, letting AI assistants (Claude, Codex, etc.) open `.rdc` captures, inspect GPU frames, debug shaders/pixels, compare captures, and export evidence — all without manual UI.

The [`renderdoc` skill](skills/renderdoc/SKILL.md) guides frame analysis, pixel and shader debugging, performance checks and regression tests. It uses this fork's `renderdoc-mcp` server and `renderdoc-cli` executable. See [how the skill works](docs/skill-integration.md) and [third-party notices](THIRD-PARTY-NOTICES.md).

## Demo

<p align="center">
  <img src="docs/demo/demo-en.png" alt="Demo" width="600">
</p>

## Features

| Area | What you can do |
|------|----------------|
| Session & Capture | Open captures, live-capture frames, inspect metadata |
| Frame Navigation | List events/draws, jump to any event |
| Pipeline & Shaders | Inspect fixed-function state, actual resource/sampler bindings, shader disassembly/reflection, and live constant buffers |
| Resources & Passes | Analyze frame structure, pass dependencies, resource usage |
| Pixel & Shader Debug | Pixel history, pick pixel, debug pixel/vertex/thread |
| Export | Render targets, textures, buffers, meshes, snapshots |
| Diff & Assertions | Compare captures, assert pixels/state/images for CI |

## Download

Build this fork from source below, or obtain a published fork package from [GitHub Releases](https://github.com/zxsama/renderdoc-mcp/releases) when available. The zip contains:

| File | Description |
|------|-------------|
| `bin/renderdoc-mcp.exe` | MCP server (stdio) |
| `bin/renderdoc-cli.exe` | CLI for shell & CI |
| `bin/renderdoc.dll` / `renderdoc.json` | Bundled RenderDoc runtime |
| `skills/renderdoc/` | Codex workflow skill |
| `install-codex.ps1` | One-click Codex Desktop installer |

## Client Configuration

### Codex Desktop

Run `.\install-codex.ps1` from the unpacked release to configure Codex and install the skill. Invoke it with `$renderdoc`. If an external manager maintains the skill or a symlink, run `.\install-codex.ps1 -SkipSkillInstall` to leave the skill directory untouched.

For manual setup, use the following table in `~/.codex/config.toml`. Set `command` to the full executable path if the binary is outside the client's PATH.

```toml
[mcp_servers.renderdoc-mcp]
command = 'renderdoc-mcp.exe'
args = []
startup_timeout_sec = 30
tool_timeout_sec = 600
```

### Claude Code

```json
{
  "mcpServers": {
    "renderdoc-mcp": {
      "command": "renderdoc-mcp.exe",
      "args": []
    }
  }
}
```

## Build From Source

```bash
cmake -B build -DRENDERDOC_DIR=<path-to-renderdoc-source>
cmake --build build --config Release
```

Enable `-DBUILD_TESTING=ON` to build the tests, then run `ctest --test-dir build -C Release --output-on-failure`. The native CLI runs one command per capture invocation; see [CLI examples](skills/renderdoc/references/cli.md). Use MCP for repeated queries and same-session shader edit/replay.

On Windows, use `scripts/package-release.ps1` with the matching RenderDoc source and build directories. The installer backs up replaced files under the Codex backup directory. See [upgrade and verification](docs/skill-integration.md#install-and-verify).

| Variable | Required | Description |
|----------|----------|-------------|
| `RENDERDOC_DIR` | Yes | RenderDoc source root |
| `RENDERDOC_BUILD_DIR` | No | RenderDoc build output (if non-standard location) |

## Architecture

![Architecture](docs/architecture.png)

## License

[MIT](LICENSE). RenderDoc itself is under its [own license](https://github.com/baldurk/renderdoc/blob/v1.x/LICENSE.md).
