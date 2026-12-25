# 连接、抓帧和回放

## 找不到工具

先分清三项。Skill 名是 `renderdoc`，stdio 服务为 `renderdoc-mcp`，单次命令用 `renderdoc-cli`。Skill 链接只负责加载说明。服务必须在执行分析的客户端启用。

1. 查看当前客户端的工具清单，搜索 `session_status` 和 `open_capture`。在 Windows 上可查 `Get-Command renderdoc-mcp,renderdoc-cli -All`。Codex 另查 `codex mcp get renderdoc-mcp --json`，确认启用状态、绝对路径、参数和超时。优先核对注册的命令与相邻 `renderdoc.dll`。PATH 与配置可能指向不同副本。
2. 由外部工具管理客户端配置时，核对同名服务的启用范围和实际生效的客户端配置。stdio 直接启动本机可信的 `renderdoc-mcp.exe`，参数为空列表。服务只注册一次。避免在共享片段和多个配置模板中重复定义。不要为修复连接而覆盖其他服务、认证或重跑带有旧 Skill 的整包安装。
3. 区分进程启动和单次请求超时。进程退出先看退出码与 stderr。启动成功后大帧打开很慢，先确认是否还在回放，再按所在客户端调整工具调用超时。不要在同一个控制器上重复发起打开请求。
4. 用新客户端连接验证 `tools/list` 和 `session_status`。在空闲连接打开一份已知有效的本地帧，读 `get_capture_info` 和 `list_events {"limit":5}`，最后 `close_capture` 并确认 `isOpen=false`。配置可见、工具可调用、真实回放通过要分别记录。旧会话可能保留启动时的工具清单。
5. 若 MCP 暂不可用，用 [CLI](cli.md) 先查 `info` 和目标事件。若两边都打不开同一帧，再查文件、运行库和驱动。Python `rdc-cli` 的 daemon、VFS、远程回放、Android 配置及专用超时变量不适用于此原生服务。

## 抓取新帧

已有可用抓帧时直接分析。确需启动程序时，`capture_frame` 接收 `exePath`，可选 `workingDir`、`cmdLine`、`delayFrames`、`outputPath`。它会新启程序、延迟指定帧数抓取并打开结果。要捕获正在运行的实例，先确认目标进程及其已有抓帧入口，避免重复启动或干扰现有编辑器。

工作目录要能解析相对资源路径。保留场景、地图与图形 API 所需参数，按首帧和场景加载时间选择延迟，指定不会覆盖已有证据的路径。打开后核对 API、场景与目标事件。

## 按现象定位

| 现象 | 先检查 |
|---|---|
| 路径不存在、文件打不开 | 绝对路径、引号、访问权限、文件完整性、原始错误。怀疑路径编码时可用受控的短路径副本并比对哈希 |
| 回放不支持或降级 | 捕获 API、GPU、驱动和运行库版本、`degraded` 与 `get_log`。必要时换兼容环境并注明证据限制 |
| 应用退出或场景缺资源 | `workingDir`、`cmdLine`、启动日志和所需文件 |
| 无抓帧结果 | API 加载、应用寿命、首个渲染或呈现帧、抓取延迟和冲突的图形层。无 Present 的工作负载可检查应用是否提供显式抓帧边界 |
| Vulkan 层冲突 | 根据错误核对已注册的 manifest 和运行库版本。仅有超时不足以判定注册冲突 |
| Shader 为空或无法单步 | 当前 EID、有效绑定、调试数据、着色阶段和 API 支持 |
| 导出时找不到 RT | 检查深度写入、Dispatch、Copy 或 Marker，定位写入者并按资源 ID 导出 |

只清理本次创建的连接与临时产物，保留用户正在使用的程序和原始抓帧。
