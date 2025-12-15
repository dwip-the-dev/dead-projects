import cv2
import numpy as np
import time
import threading
import requests
from flask import Flask, request

CAM_URL = 0              
LIGHT_ON = "white"
LIGHT_OFF = "black"

MODE = "auto"              
current_color = LIGHT_OFF
NO_PERSON_TIMEOUT = 0.35

CONFIDENCE_THRESHOLD = 0.32
MIN_BOX_SIZE = 60
PERSON_CLASS = 15

PROTOTXT = "mobilenet_ssd.prototxt"
MODEL = "mobilenet_ssd.caffemodel"

app = Flask(__name__)

@app.route("/mode")
def set_mode():
    global MODE, current_color
    MODE = request.args.get("v", "auto")

    if MODE == "force_on":
        current_color = LIGHT_ON
    elif MODE == "force_off":
        current_color = LIGHT_OFF

    requests.get("http://127.0.0.1:5000/set?c=" + current_color)
    return "OK"


@app.route("/set")
def set_color():
    global current_color
    current_color = request.args.get("c", current_color)
    return "OK"


@app.route("/status")
def status():
    return f"{current_color}|{MODE}"


@app.route("/light")
def light_page():
    return """
    <html><body style='margin:0;background:black;height:100vh;width:100vw;'>
    <script>
        async function tick(){
            let t = await (await fetch('/status')).text();
            let a = t.split('|');
            document.body.style.background = a[0];
        }
        setInterval(tick, 40);
    </script>
    </body></html>
    """


@app.route("/remote")
def remote_page():
    return """
    <html>
    <body style='background:#111;color:white;font-family:Arial;padding:20px;'>

    <h1>Smart Light Remote</h1>

    <button onclick="fetch('/mode?v=force_on')" 
        style='font-size:24px;padding:10px;margin:5px;'>Force ON</button>

    <button onclick="fetch('/mode?v=force_off')" 
        style='font-size:24px;padding:10px;margin:5px;'>Force OFF</button>

    <button onclick="fetch('/mode?v=auto')" 
        style='font-size:24px;padding:10px;margin:5px;'>AUTO MODE</button>

    </body>
    </html>
    """


def start_server():
    app.run(host="0.0.0.0", port=5000, debug=False, use_reloader=False)

def ai_loop():
    global MODE, current_color

    print("🔥 Loading ultra-optimized MobileNet SSD…")
    net = cv2.dnn.readNetFromCaffe(PROTOTXT, MODEL)

    cap = cv2.VideoCapture(CAM_URL)

    clahe = cv2.createCLAHE(clipLimit=1.5, tileGridSize=(4,4))
    prev_gray = None
    frames_with_person = 0
    last_seen_time = 0
    state = "off"

    print("🔥 Light Page → /light")
    print("📱 Remote → /remote")

    while True:
        ret, frame = cap.read()
        if not ret:
            continue

        if MODE == "force_on":
            cv2.imshow("Camera", frame)
            continue

        if MODE == "force_off":
            cv2.imshow("Camera", frame)
            continue

        small = cv2.resize(frame, (224, 224))

        gray = cv2.cvtColor(small, cv2.COLOR_BGR2GRAY)
        gray = cv2.bilateralFilter(gray, 5, 75, 75)
        gray = clahe.apply(gray)


        gray = cv2.medianBlur(gray, 3)
        kernel = np.ones((3,3), np.uint8)
        gray = cv2.morphologyEx(gray, cv2.MORPH_OPEN, kernel)

        if prev_gray is not None:
            diff = cv2.absdiff(prev_gray, gray)
            _, mask = cv2.threshold(diff, 18, 255, cv2.THRESH_BINARY)
            motion_area = np.sum(mask) / 255
        else:
            motion_area = 999   
        prev_gray = gray.copy()

        if motion_area < 450:
            cv2.imshow("Camera", frame)
            continue

        gray3 = cv2.cvtColor(gray, cv2.COLOR_GRAY2BGR)
        blob = cv2.dnn.blobFromImage(
            gray3, 0.00392, (224, 224), 0,
            swapRB=False, crop=False
        )
        net.setInput(blob)
        det = net.forward()

        found_person = False

        for i in range(det.shape[2]):
            conf = det[0,0,i,2]
            cid = int(det[0,0,i,1])

            if cid != PERSON_CLASS:
                continue

            if conf < CONFIDENCE_THRESHOLD:
                continue

            found_person = True
            break

        if found_person:
            frames_with_person += 1
        else:
            frames_with_person = 0

        real_person = frames_with_person >= 2

        if real_person and state != "on":
            current_color = LIGHT_ON
            requests.get("http://127.0.0.1:5000/set?c=" + current_color)
            state = "on"
            print("🧍 PERSON → LIGHT ON")

        elif (not real_person) and (time.time() - last_seen_time > NO_PERSON_TIMEOUT):
            if state != "off":
                current_color = LIGHT_OFF
                requests.get("http://127.0.0.1:5000/set?c=" + current_color)
                state = "off"
                print("🌑 EMPTY → LIGHT OFF")

        if real_person:
            last_seen_time = time.time()

        cv2.imshow("Camera", frame)

    cap.release()
    cv2.destroyAllWindows()

if __name__ == "__main__":
    threading.Thread(target=start_server, daemon=True).start()
    ai_loop()
