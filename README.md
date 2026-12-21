<p align="center"><img src="Art/Logo.png" width="104" alt="Meta World AI Network Socket"></p>

# Meta World AI Network Socket

**AIVFX · Unreal Engine 5.8 · Windows x64 · C++ source preview 0.1.0**

Give a character a small set of actions. Send weather and nearby danger to an external AI over WebSocket or TCP. A Behavior Tree task writes the selected action into a Blackboard key, where your game decides how to respond.

**Free for personal, non-commercial use.** AIVFX INC. retains copyright. Commercial use requires a separate application and written license **before use**. The fee is **USD 200**. [Read the license](LICENSE) · [Apply through AIVFX](https://aivfx.ai) · [Get help on Discord](https://discord.gg/Xxdv2YN3wp) · [中文快速入门](README.zh-CN.md)

### What the sample does

The included DecisionLab project creates a real Behavior Tree, changes actor tags and checks the Blackboard over both transports. The sample bridge gives an external language model a civilian NPC policy and four demonstrations. It constrains the answer to the supplied choices. The table shows the expected result for each example.

| Rain | Combat nearby | Blackboard action |
| --- | --- | --- |
| No | No | `Patrol` |
| Yes | No | `SeekShelter` |
| No | Yes | `TakeCover` |
| Yes | Yes | `TakeCover` |

The sample tests decisions using game state. Your project supplies movement, cover locations and animation. The plugin performs no image analysis. All inference runs in a separate process. Meta World’s embedded AI, engine files, Python dependencies and model weights are excluded.

### Try the sample on Windows

You need UE 5.8 with its C++ build toolchain, Python 3.11 or later, and a running decision service. The steps below use an external local model. You can also implement the [wire protocol](#wire-protocol) directly.

**1. Start the model.** Install [llama.cpp](https://github.com/ggml-org/llama.cpp) separately. Download `qwen2.5-0.5b-instruct-q4_k_m.gguf` from [Qwen's model repository](https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF) under its own terms. In PowerShell, in the model folder with `llama-server` on your PATH, run

```powershell
llama-server -m .\qwen2.5-0.5b-instruct-q4_k_m.gguf --alias qwen-local --host 127.0.0.1 --port 18186 -c 2048 -t 4 -ngl 0 -np 1 --no-webui
```

**2. Start the bridge.** Open another PowerShell window at the repository root.

```powershell
py -3.13 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r .\Examples\Bridge\requirements.txt
.\.venv\Scripts\python.exe .\Examples\Bridge\bridge.py
```

Change `-3.13` if you use another supported Python version. The bridge listens on loopback and sends requests to `http://127.0.0.1:18186/v1/chat/completions`. Use `--endpoint` and `--model` for a different server supporting the llama.cpp `grammar` field. Use `--policy` to replace the sample prompt and disable its four demonstrations. The example processes inference requests serially.

**3. Run DecisionLab.** Open another PowerShell window at the repository root. For the first run, copy the plugin into the sample project, build the editor target and launch the example. Adjust the UE path if needed.

```powershell
$UE = 'C:\Program Files\Epic Games\UE_5.8'
$Lab = (Resolve-Path .\Examples\DecisionLab).Path
New-Item -ItemType Directory -Path "$Lab\Plugins" -Force | Out-Null
Copy-Item .\MetaWorldAINetworkSocket "$Lab\Plugins" -Recurse -Force
& "$UE\Engine\Build\BatchFiles\Build.bat" DecisionLabEditor Win64 Development "-Project=$Lab\DecisionLab.uproject" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "Build failed" }
& "$UE\Engine\Binaries\Win64\UnrealEditor.exe" "$Lab\DecisionLab.uproject" -game -log
```

The sample runs on the engine's empty Entry map. Look for eight `MWLAB` decisions, then `MWLAB PASS` in the log. For headless testing, run `UnrealEditor-Cmd.exe` with the same project and `-game -MWLabExit -NullRHI -unattended -nosound`. Check the log for the pass marker. These are regression checks on the demonstrated scenarios. Model behavior can vary on new inputs. Stop the bridge and model server with Ctrl+C in their respective terminals.

### Connect your character

1. Copy the entire `MetaWorldAINetworkSocket` folder to your C++ project's `Plugins` folder. Enable the plugin and rebuild the project. The example project shows the dependency declarations.
2. Add the **Meta World AI Network Socket** component to the pawn or its AI controller. Select WebSocket (`ws://127.0.0.1:18187`) or TCP (numeric address `127.0.0.1`, port `18188`).
3. Add the actor tag `MW.Rain` to an active weather actor. Tag active danger actors `MW.Combat`. Remove tags when conditions end. Rain is global. Combat defaults to a radius of 3,000 cm around the pawn. Zero makes combat global. The component samples tags at request time.
4. For explicit signals, call **Set Environment** with the latest rain and combat flags. A true signal or a matching tag enables that condition. Disable **Observe Tags** to use only signals and avoid a world scan.
5. Create a **Name** key in the Blackboard. Add **Meta World - Ask External AI** to your Behavior Tree and select that key. On success, branch on its value. The task clears a valid output key before it starts. Provide a fallback branch on failure.
6. For Blueprints without a tree, bind **On Decision** and call **Request Decision**. A false return means the request did not start. Only one request may be pending per component. **Cancel Decision** ends it without broadcasting a result.

### Wire protocol

One request and one reply per connection. Use a UTF-8 WebSocket text message or a single UTF-8 JSON line ending in LF over TCP. Keep messages within 8 KiB. Example request and reply, in order

```json
{"version":1,"id":"0123456789ABCDEF0123456789ABCDEF","rain":true,"combat":false,"context":"","actions":["Patrol","SeekShelter","TakeCover"]}
```

```json
{"id":"0123456789ABCDEF0123456789ABCDEF","action":"SeekShelter"}
```

Echo the 32-digit hexadecimal ID exactly. Choose one of 1–16 action names, using letters, digits, underscores or hyphens, up to 48 characters each. Reserve `None` for failure. Keep context within 256 characters. The default timeout is eight seconds. A missing, mismatched or unlisted answer fails the task. The game receives an action name and never executes model-generated code.

The sample bridge has no authentication. Keep it on loopback. Plain TCP and `ws` traffic are unencrypted. For a remote deployment use an appropriately protected service, keep credentials on the server and keep sensitive information out of context. This preview was tested on Win64 with UE 5.8.4, local WebSocket and TCP, Python 3.13, llama.cpp and Qwen2.5-0.5B-Instruct Q4_K_M.

### Commercial requests

Use the [AIVFX website](https://aivfx.ai) to tell us the product name, intended licensee, project and planned commercial use. You may also ask for the licensing contact on [Discord](https://discord.gg/Xxdv2YN3wp). Keep private information out of public channels. Wait for the written grant before commercial use. The scope of the grant is set out in that agreement.
