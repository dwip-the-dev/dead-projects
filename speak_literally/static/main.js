const enableBtn = document.getElementById("enable");
const ptt = document.getElementById("ptt");
const statusEl = document.getElementById("status");

const WS_PROTO = location.protocol === "https:" ? "wss" : "ws";
const ws = new WebSocket(`${WS_PROTO}://${location.host}/ws`);
ws.binaryType = "arraybuffer";

let audioCtx = null;
let micStream = null;
let sourceNode = null;
let processorNode = null;
let gainNode = null;

let isTalking = false;
let micReady = false;

let playQueue = [];
let playing = false;

function setStatus(t) {
  statusEl.innerText = t;
}

function log(...a) {
  console.log("[speak_literally]", ...a);
}

enableBtn.onclick = async () => {
  try {

    micStream = await navigator.mediaDevices.getUserMedia({
      audio: {
        echoCancellation: false,
        noiseSuppression: false,
        autoGainControl: false
      }
    });

    log("Mic permission granted");

    audioCtx = new AudioContext({ sampleRate: 48000 });
    if (audioCtx.state === "suspended") {
      await audioCtx.resume();
    }

    sourceNode = audioCtx.createMediaStreamSource(micStream);

    gainNode = audioCtx.createGain();
    gainNode.gain.value = 2.0; 

    processorNode = audioCtx.createScriptProcessor(2048, 1, 1);

    sourceNode.connect(gainNode);
    gainNode.connect(processorNode);
    processorNode.connect(audioCtx.destination);

    processorNode.onaudioprocess = (e) => {
      if (!isTalking) return;
      if (ws.readyState !== WebSocket.OPEN) return;

      const samples = e.inputBuffer.getChannelData(0);
      ws.send(samples.buffer); 
    };

    micReady = true;
    enableBtn.disabled = true;
    ptt.disabled = false;
    setStatus("MIC READY");

  } catch (err) {
    console.error("Mic error:", err);
    setStatus("MIC DENIED");
  }
};

function playPCM(buffer) {
  playQueue.push(buffer);
  if (!playing) playNext();
}

function playNext() {
  if (playQueue.length === 0) {
    playing = false;
    return;
  }

  playing = true;
  const buf = playQueue.shift();
  const samples = new Float32Array(buf);

  const audioBuffer = audioCtx.createBuffer(1, samples.length, 48000);
  audioBuffer.getChannelData(0).set(samples);

  const src = audioCtx.createBufferSource();
  src.buffer = audioBuffer;
  src.connect(audioCtx.destination);
  src.start();

  src.onended = playNext;
}

ws.onopen = () => log("WS connected");

ws.onmessage = (e) => {
  if (e.data instanceof ArrayBuffer) {
    playPCM(e.data);
    return;
  }

  const msg = JSON.parse(e.data);

  if (msg.type === "PTT_GRANTED") {
    isTalking = true;
    ptt.classList.add("pressed");
    setStatus("TRANSMITTING");
  }

  if (msg.type === "PTT_DENIED") {
    setStatus("CHANNEL BUSY");
  }

  if (msg.type === "CHANNEL_FREE") {
    isTalking = false;
    ptt.classList.remove("pressed");
    setStatus("IDLE");
  }
};

function pttDown() {
  if (!micReady) return;
  ws.send(JSON.stringify({ type: "PTT_REQUEST" }));
}

function pttUp() {
  if (!micReady) return;
  ws.send(JSON.stringify({ type: "PTT_RELEASE" }));
}

ptt.onmousedown = pttDown;
ptt.onmouseup = pttUp;

ptt.ontouchstart = (e) => {
  e.preventDefault();
  pttDown();
};

ptt.ontouchend = (e) => {
  e.preventDefault();
  pttUp();
};

ptt.disabled = true;
setStatus("CLICK ENABLE MIC");

