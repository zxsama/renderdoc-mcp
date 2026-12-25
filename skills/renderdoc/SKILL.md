---
name: renderdoc
description: 分析 RenderDoc 抓帧（.rdc），定位 GPU 帧、Pass、Draw、Dispatch、资源依赖、Shader、Pixel History、像素与性能问题，比较两帧、验证回放修改或排查抓帧与 renderdoc-mcp 连接。适用于 UE 和其他图形程序的 GPU 调试。
---

# RenderDoc

## 从用户指定的目标开始

1. 确认文件与问题。优先使用指定的抓帧、EID、材质、资源或像素。有多个同名文件时核对路径、大小与内容。单个 Draw 问题直接查该事件，整帧解析再展开各阶段。
2. 交互分析使用 MCP 服务 `renderdoc-mcp`。先查 `session_status`。已打开目标帧就复用，另有用户会话时用独立连接或 [原生 CLI](references/cli.md)。`open_capture {"path":"/path/to/frame.rdc"}` 会替换当前帧。
3. 打开后查 `get_capture_info` 的路径、API、`degraded` 和事件数。用 `get_log` 检查异常，按需选 `list_passes`、`list_events` 或 `list_draws`。零 Draw 时继续看 Dispatch、Clear、Copy 和 Present。事件总数不能当最大 EID。
4. 只读下表中任务需要的页面。工具缺失时先查[连接与回放](references/capture-troubleshooting.md)，独立查询可用 `renderdoc-cli`。

| 要回答的问题 | 按需阅读 |
|---|---|
| 这一帧如何生成，谁写入或消费了纹理、深度或 Buffer | [帧与资源流](references/frame-analysis.md) |
| 物体消失、颜色或阴影异常、追像素、查常量、顶点或计算线程 | [画面与 Shader 调试](references/visual-debugging.md) |
| 哪个阶段耗时，有无未使用的输出 | [性能与计数器](references/performance.md) |
| 如何在同一次回放中对照修改并还原 Shader | [Shader 替换与还原](references/shader-edit-replay.md) |
| 两帧哪里开始不同，如何做回归和断言 | [跨帧比较与 CI](references/regression-ci.md) |
| 抓取程序、排查 MCP 未注册、启动超时或回放失败 | [连接、抓帧和回放](references/capture-troubleshooting.md) |
| 单次查询、命令行导出或自动化 | [原生 CLI](references/cli.md) |

## 取证与交付

- 同一回放控制器串行操作。以当前 `tools/list` 为准，先过滤、限量、读摘要。支持 `eventId` 的查询显式指定事件。读取状态不等于切换事件，导出前立即 `goto_event` 到目标写入。展示阶段完成结果要找到最后一次相关写入。
- 用实际返回的 `ResourceId::…`、附件槽、格式和子资源核对输入输出。反射只说明声明，绑定和常量内容要实查。常量块 `index` 取自 `list_cbuffers`。无法解析的绑定标为未知。
- 检查导出的图片，配合原始数值解读 HDR、深度与色彩空间。跨帧先按用途配对，分别定位 EID 和资源。合成 Pass、依赖、三角形数可用于筛选，耗时结论需要实测。
- 先给结论，再列抓帧、Pass/EID、资源及子资源、关键数值或图片。区分观察、推断和待验证项。结束时即使中途失败，也要撤销本次替换，按需恢复借用会话的事件，只对本次打开的会话执行 `close_capture` 或 `diff_close`。

## 维护

发现说明过时，用当前工具接口和实测核实后直接修订并简要告知。只读任务仅报告差异。查上游时按[来源与版本](THIRD-PARTY-NOTICES.md)逐项比对，保留本机可用的工作流和许可。
