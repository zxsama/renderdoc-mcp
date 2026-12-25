# RenderDoc skill

The [`renderdoc` skill](../skills/renderdoc/SKILL.md) routes each request to the relevant procedure. The [source list and licenses](../skills/renderdoc/THIRD-PARTY-NOTICES.md) travel with the skill when it is installed separately.

| Component | Use |
|---|---|
| `skills/renderdoc/` | Discoverable instructions and task references. In Codex, invoke `$renderdoc`. |
| `renderdoc-mcp` | Persistent stdio server for one replay session. Query the actual tool schema before calling a tool. |
| `renderdoc-cli` | Independent shell queries and CI assertions. Each command opens its own session. |

## Install and verify

From the extracted Windows package, run `.\install-codex.ps1`. The installer updates the `renderdoc-mcp` command and arguments in Codex, preserving existing custom settings. A fresh server entry has a 30-second startup timeout and a 600-second tool timeout. Prefer an absolute path when configuring a client manually.

- For a regular installation, the new entry is `skills/renderdoc` under the Codex home. An existing directory with the previous packaged `renderdoc-mcp` skill header is backed up outside discovery. Omit `-Force` to keep backups.
- When a separate manager owns the skill, run `.\install-codex.ps1 -SkipSkillInstall`. This updates the native package and MCP registration without writing to the client's skill directory. Point the manager at `skills/renderdoc` and keep one discoverable entry per client.
- In a fresh client, verify that `$renderdoc` is available and `codex mcp get renderdoc-mcp --json` reports an enabled stdio server. Use `session_status` on an idle connection, open a known capture, check `get_capture_info` and `list_events`, then close it. See [connection troubleshooting](../skills/renderdoc/references/capture-troubleshooting.md).

## Integration boundaries

The [frame guide](../skills/renderdoc/references/frame-analysis.md) treats dependencies as possible resource-level edges. The [visual guide](../skills/renderdoc/references/visual-debugging.md) verifies bindings, subresources and pixel writes. Use measured counters for [performance](../skills/renderdoc/references/performance.md), one persistent session for [shader replacement](../skills/renderdoc/references/shader-edit-replay.md), and independently matched rendering operations for [regression tests](../skills/renderdoc/references/regression-ci.md).

The [native CLI examples](../skills/renderdoc/references/cli.md) use this repository's executable. Python daemon commands, virtual filesystem paths, remote replay flags and Android setup belong to a separate tool. Validate any imported recipes against the installed MCP schema and CLI usage.
