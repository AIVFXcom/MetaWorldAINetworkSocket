# Meta World AI Network Socket 中文快速入门

**AIVFX · UE 5.8 · Windows x64 · 0.1.0 源码预览版**

个人非商业用途免费。AIVFX INC. 保留著作权。商用须提前申请，取得单独的书面授权后方可使用，许可费为 **200 美元**。个人承接付费项目、为公司开发、计划出售或靠广告获利的项目均属于商用。具体授权范围以书面许可为准。[查看许可全文](LICENSE) · [向 AIVFX 申请](https://aivfx.ai) · [Discord 客服](https://discord.gg/Xxdv2YN3wp)

## 先跑通示例

按[英文安装说明](README.md#try-the-sample-on-windows)依次执行三组 PowerShell 命令。每组使用一个独立窗口。

1. 用 llama.cpp 在本机启动外部模型。示例选用 Qwen2.5-0.5B-Instruct 的 Q4_K_M 文件，端口为 18186。模型、推理程序及其授权独立提供。
2. 在仓库根目录安装 Python 示例依赖并执行 `Examples/Bridge/bridge.py`。它只监听本机的 WebSocket 18187 和 TCP 18188 两个端口。
3. 将插件复制到 `Examples/DecisionLab/Plugins`，编译 DecisionLabEditor 并运行。示例使用空白地图，观察日志中的 `MWLAB`。两种传输各运行四次，最后应出现 `MWLAB PASS`。用完后在模型和桥接窗口分别按 Ctrl+C 结束服务。

## 接入角色

- 给 Pawn 或 AI Controller 添加 **Meta World AI Network Socket** 组件。行为树的黑板中创建一个 **Name** 类型的键，在 **Meta World - Ask External AI** 任务中选中它。
- 下雨时给天气 Actor 加上 `MW.Rain`，战斗发生时给相应 Actor 加上 `MW.Combat`。事件结束后移除标签。雨天对整张地图有效，战斗默认只影响 30 米内的角色。也可关闭 Observe Tags，由游戏逻辑调用 Set Environment 直接传入状态。
- 在行为树中按黑板值分支。示例平时选择 `Patrol` 巡逻，下雨选择 `SeekShelter` 避雨，战斗时优先选择 `TakeCover` 找掩体。具体移动、动画和掩体位置由游戏实现。请求超时或返回未知动作时走失败分支。
- 示例用四组提示演示引导外部模型，只读取游戏状态与标签。插件不分析屏幕画面，不含 Meta World 内置 AI。替换服务时可按[通信协议](README.md#wire-protocol)自行实现，并自定义允许的动作。

默认桥接仅用于本机开发。请勿将服务直接暴露到公网，或把密钥、个人资料写入上下文。
