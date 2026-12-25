<p align="center">
  <img src="docs/logo.png" alt="renderdoc-mcp" width="400"><br>
  <b>面向 AI 的 RenderDoc GPU 帧调试工具</b><br><br>
  <a href="https://github.com/JiaboLi-GitHub/renderdoc-mcp/actions/workflows/release.yml"><img src="https://github.com/JiaboLi-GitHub/renderdoc-mcp/actions/workflows/release.yml/badge.svg" alt="Release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="License: MIT"></a><br>
  <a href="https://oosmetrics.com/repo/JiaboLi-GitHub/renderdoc-mcp"><img src="https://api.oosmetrics.com/api/v1/badge/achievement/5ab44894-4c44-4fee-903d-9dd6f86d2d46.svg" alt="oosmetrics：Graphics 加速度榜 Top 3"></a>
  <a href="https://oosmetrics.com/repo/JiaboLi-GitHub/renderdoc-mcp"><img src="https://api.oosmetrics.com/api/v1/badge/achievement/90a5455c-2c8f-43c3-868d-61c5b0811f78.svg" alt="oosmetrics：Backend 加速度榜 Top 6"></a><br>
  <a href="README.md">English</a> | <b>简体中文</b>
</p>

---

renderdoc-mcp 是一个基于 RenderDoc Replay API 的 MCP Server 和 CLI，提供结构化工具，让 AI 助手（Claude、Codex 等）可以直接打开 `.rdc` 抓帧、分析 GPU 帧、调试 Shader/像素、对比抓帧、导出证据 — 无需手动操作 UI。

[`renderdoc` Skill](skills/renderdoc/SKILL.md) 按任务提供帧分析、像素和 Shader 调试、性能检查与回归验证指引。交互回放使用 `renderdoc-mcp` 服务，独立查询使用 `renderdoc-cli`。详见[使用与整合说明](docs/skill-integration.md)和[第三方声明](THIRD-PARTY-NOTICES.md)。

## 演示

<p align="center">
  <img src="docs/demo/demo.png" alt="演示" width="600">
</p>

## 功能概览

| 模块 | 能力 |
|------|------|
| 会话与抓帧 | 打开抓帧、实时抓帧、查看元信息 |
| 帧导航 | 列出事件/draw call、跳转到任意事件 |
| 管线与 Shader | 查看固定功能管线状态、实际资源/采样器绑定、Shader 反汇编/反射与常量实际值 |
| 资源与 Pass | 分析帧结构、pass 依赖、资源使用情况 |
| 像素与 Shader 调试 | 像素历史、拾取像素、调试像素/顶点/线程 |
| 导出 | 渲染目标、纹理、Buffer、Mesh、快照 |
| Diff 与断言 | 对比两次抓帧，断言像素/状态/图片用于 CI |

## 下载

可以按下方说明构建此 fork；发布后的 fork 安装包可从 [GitHub Releases](https://github.com/zxsama/renderdoc-mcp/releases) 获取。压缩包内容：

| 文件 | 说明 |
|------|------|
| `bin/renderdoc-mcp.exe` | MCP Server（stdio） |
| `bin/renderdoc-cli.exe` | CLI，用于 Shell 和 CI |
| `bin/renderdoc.dll` / `renderdoc.json` | 内置的 RenderDoc 运行时 |
| `skills/renderdoc/` | Codex 工作流 skill |
| `install-codex.ps1` | Codex Desktop 一键安装脚本 |

## 客户端配置

### Codex Desktop

在解压后的安装包目录运行 `.\install-codex.ps1`，用 `$renderdoc` 调用 Skill。如果已用软链接或独立工具管理 Skill，运行 `.\install-codex.ps1 -SkipSkillInstall` 即可保留原有入口。

手动注册时，在 `~/.codex/config.toml` 使用下面的配置。如果客户端的 PATH 找不到程序，把 `command` 改为可执行文件的完整路径。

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

## 从源码构建

```bash
cmake -B build -DRENDERDOC_DIR=<path-to-renderdoc-source>
cmake --build build --config Release
```

添加 `-DBUILD_TESTING=ON` 构建测试，再运行 `ctest --test-dir build -C Release --output-on-failure`。原生 CLI 每次打开一个 capture 并执行一条命令，具体见 [CLI 用法](skills/renderdoc/references/cli.md)；连续查询和同会话 Shader 编辑使用 MCP。

Windows 下通过 `scripts/package-release.ps1` 指定匹配的 RenderDoc 源码和构建目录生成安装包。安装器将被替换的文件保存在 Codex 备份目录。详见[升级和验证](docs/skill-integration.md#install-and-verify)。

| 变量 | 必需 | 说明 |
|------|------|------|
| `RENDERDOC_DIR` | 是 | RenderDoc 源码根目录 |
| `RENDERDOC_BUILD_DIR` | 否 | RenderDoc 构建输出目录（非默认位置时使用） |

## 架构

![架构](docs/architecture.png)

## 开源协议

[MIT](LICENSE)。RenderDoc 本身遵循其[上游许可证](https://github.com/baldurk/renderdoc/blob/v1.x/LICENSE.md)。
