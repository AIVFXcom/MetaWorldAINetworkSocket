"""External AI example for Meta World AI Network Socket. Copyright 2026 AIVFX INC."""
import argparse
import asyncio
import json
import re
import urllib.request
from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed

MAX_BYTES = 8192
POLICY = """Predict a civilian NPC action. Return just the correct action index.
Danger overrides weather. Choose TakeCover in combat, SeekShelter in rain, Patrol when safe."""
# Demonstrations for the small example model, never returned as a fallback.
EXAMPLES = [
    ("Weather: clear. Situation: peace. Action:", "Patrol"),
    ("Weather: rain. Situation: peace. Action:", "SeekShelter"),
    ("Weather: clear. Situation: war. Action:", "TakeCover"),
    ("Weather: rain. Situation: war. Action:", "TakeCover"),
]

def infer(data, endpoint, model, policy=POLICY):
    """Delegate selection to llama.cpp. The game validates the returned name again."""
    actions = data["actions"]
    if (data.get("version") != 1 or not isinstance(data["id"], str)
            or re.fullmatch(r"[0-9a-fA-F]{32}", data["id"]) is None
            or not isinstance(actions, list) or not 1 <= len(actions) <= 16
            or not all(isinstance(a, str) and re.fullmatch(r"[\w-]{1,48}", a) for a in actions)
            or not all(isinstance(data[k], bool) for k in ("rain", "combat"))
            or not isinstance(data["context"], str) or len(data["context"]) > 256):
        raise ValueError("invalid request")
    weather = "rain" if data["rain"] else "clear"
    situation = "war" if data["combat"] else "peace"
    observation = f"Weather: {weather}. Situation: {situation}. Action:"
    labels = [str(i) for i in range(len(actions))]
    legend = ", ".join(f"{i}={a}" for i, a in enumerate(actions))
    messages = [{"role": "system", "content": f"{policy} Actions: {legend}"}]
    if policy == POLICY:
        for scene, example in EXAMPLES:
            if example in actions:
                messages.extend([{"role": "user", "content": scene},
                                 {"role": "assistant", "content": str(actions.index(example))}])
    if data["context"]:
        observation = f"Context: {data['context']}\n" + observation
    messages.append({"role": "user", "content": observation})
    body = {
        "model": model, "temperature": 0, "max_tokens": 8, "stream": False,
        "messages": messages,
        "grammar": "root ::= " + " | ".join(json.dumps(v) for v in labels),
    }
    req = urllib.request.Request(endpoint, data=json.dumps(body).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=12) as resp:
        index = json.load(resp)["choices"][0]["message"]["content"].strip()
    if index not in labels:
        raise ValueError("unexpected action")
    return {"id": data["id"], "action": actions[int(index)]}

async def main(args):
    gate = asyncio.Semaphore(1)
    async def choose(raw, transport):
        try:
            data = json.loads(raw)
            async with gate:
                result = await asyncio.to_thread(infer, data, args.endpoint, args.model, args.policy)
            print(transport, data["id"], "rain", data["rain"], "combat", data["combat"],
                  "->", result["action"], flush=True)
            return json.dumps(result)
        except (ValueError, TypeError, AttributeError, KeyError, IndexError, OSError, RecursionError) as exc:
            print("Request rejected:", type(exc).__name__, flush=True)
            return '{"error":"invalid request or model unavailable"}'

    async def websocket(ws):
        try:
            async with asyncio.timeout(16):
                msg = await ws.recv()
                if isinstance(msg, str):
                    await ws.send(await choose(msg, "WS"))
        except (TimeoutError, ConnectionClosed):
            pass

    async def tcp(reader, writer):
        try:
            async with asyncio.timeout(16):
                raw = await reader.readline()
                if raw.endswith(b"\n") and len(raw) <= MAX_BYTES + 1:
                    response = await choose(raw, "TCP")
                    writer.write(response.encode() + b"\n")
                    await writer.drain()
        except (ValueError, OSError, TimeoutError):
            pass
        finally:
            writer.close()

    async with serve(websocket, "127.0.0.1", args.ws, max_size=MAX_BYTES, origins=[None, "http://127.0.0.1", "http://localhost"]), \
            await asyncio.start_server(tcp, "127.0.0.1", args.tcp, limit=MAX_BYTES) as server:
        print(f"Ready on localhost. WebSocket {args.ws}, TCP {args.tcp}", flush=True)
        await server.serve_forever()

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--endpoint", default="http://127.0.0.1:18186/v1/chat/completions")
    p.add_argument("--model", default="qwen-local")
    p.add_argument("--ws", type=int, default=18187)
    p.add_argument("--tcp", type=int, default=18188)
    p.add_argument("--policy", default=POLICY)
    try:
        asyncio.run(main(p.parse_args()))
    except KeyboardInterrupt:
        pass
