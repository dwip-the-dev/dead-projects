from fastapi import FastAPI, WebSocket
from fastapi.staticfiles import StaticFiles
from fastapi.responses import HTMLResponse
import uuid
import json
import logging

logging.basicConfig(level=logging.INFO)
log = logging.getLogger("speak_literally")

app = FastAPI()
app.mount("/static", StaticFiles(directory="static"), name="static")

clients: dict[str, WebSocket] = {}
current_speaker: str | None = None


@app.get("/")
async def index():
    return HTMLResponse(open("static/index.html").read())


@app.websocket("/ws")
async def ws_endpoint(ws: WebSocket):
    global current_speaker
    await ws.accept()

    uid = str(uuid.uuid4())[:8]
    clients[uid] = ws
    log.info(f"[+] CONNECT {uid}")

    try:
        while True:
            msg = await ws.receive()

            if msg["type"] == "websocket.disconnect":
                log.info(f"[-] DISCONNECT {uid}")
                break

            if msg.get("bytes") is not None:
                if current_speaker == uid:
                    await relay_audio(uid, msg["bytes"])
                continue

            if msg.get("text") is not None:
                data = json.loads(msg["text"])
                t = data.get("type")
                log.info(f"[{uid}] {t}")

                if t == "PTT_REQUEST":
                    if current_speaker is None:
                        current_speaker = uid
                        await safe_send(ws, {"type": "PTT_GRANTED"})
                        await broadcast({"type": "CHANNEL_BUSY"})
                        log.info(f"[TX GRANTED] {uid}")
                    else:
                        await safe_send(ws, {"type": "PTT_DENIED"})

                elif t == "PTT_RELEASE":
                    if current_speaker == uid:
                        current_speaker = None
                        await broadcast({"type": "CHANNEL_FREE"})
                        log.info(f"[TX RELEASE] {uid}")

    finally:
        clients.pop(uid, None)
        if current_speaker == uid:
            current_speaker = None
            await broadcast({"type": "CHANNEL_FREE"})

async def relay_audio(sender_id: str, audio: bytes):
    dead = []
    for uid, ws in clients.items():
        if uid == sender_id:
            continue
        try:
            await ws.send_bytes(audio)
        except Exception:
            dead.append(uid)

    for uid in dead:
        clients.pop(uid, None)
        log.info(f"[X] REMOVED DEAD {uid}")


async def broadcast(msg: dict):
    dead = []
    for uid, ws in clients.items():
        try:
            await ws.send_json(msg)
        except Exception:
            dead.append(uid)

    for uid in dead:
        clients.pop(uid, None)
        log.info(f"[X] REMOVED DEAD {uid}")


async def safe_send(ws: WebSocket, msg: dict):
    try:
        await ws.send_json(msg)
    except Exception:
        pass

