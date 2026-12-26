import cv2, mediapipe as mp, socket, struct, time
from mediapipe.tasks import python
from mediapipe.tasks.python import vision

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
ADDR = ("127.0.0.1", 5005)

face_opts = vision.FaceLandmarkerOptions(
    base_options=python.BaseOptions(model_asset_path="models/face_landmarker.task"),
    running_mode=vision.RunningMode.VIDEO, num_faces=1)
hand_opts = vision.HandLandmarkerOptions(
    base_options=python.BaseOptions(model_asset_path="models/hand_landmarker.task"),
    running_mode=vision.RunningMode.VIDEO, num_hands=1)

face_detector = vision.FaceLandmarker.create_from_options(face_opts)
hand_detector = vision.HandLandmarker.create_from_options(hand_opts)

cap = cv2.VideoCapture(0)
cap.set(cv2.CAP_PROP_FRAME_WIDTH, 640)
cap.set(cv2.CAP_PROP_FRAME_HEIGHT, 480)
start_ms = int(time.time() * 1000)

while cap.isOpened():
    ok, frame = cap.read()
    if not ok: continue
    frame = cv2.flip(frame, 1)
    rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
    mp_img = mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb)
    ts = int(time.time() * 1000) - start_ms

    eye_x, eye_y, eye_z, face_ok = 0.0, 0.0, 2.5, 0
    f_res = face_detector.detect_for_video(mp_img, ts)
    if f_res.face_landmarks:
        lm = f_res.face_landmarks[0]
        ix = (lm[468].x + lm[473].x) * 0.5
        iy = (lm[468].y + lm[473].y) * 0.5
        face_w = abs(lm[234].x - lm[454].x)
        eye_x = (ix - 0.5) * 3.4
        eye_y = -(iy - 0.5) * 2.2
        eye_z = max(1.3, min(3.8, 0.55 / max(0.08, face_w)))
        face_ok = 1

    hand_ok, pinch_dist, hand_x, hand_y = 0, 0.0, 0.0, 0.0
    joints = [0.0] * 63
    h_res = hand_detector.detect_for_video(mp_img, ts)
    if h_res.hand_landmarks:
        hlm = h_res.hand_landmarks[0]
        hand_ok = 1
        hand_x = (hlm[9].x - 0.5) * 2.2
        hand_y = (hlm[9].y - 0.5) * 2.2
        dx = hlm[4].x - hlm[8].x
        dy = hlm[4].y - hlm[8].y
        pinch_dist = (dx*dx + dy*dy) ** 0.5
        for i, p in enumerate(hlm):
            joints[i*3] = (p.x - 0.5) * 2.4
            joints[i*3+1] = -(p.y - 0.5) * 1.6
            joints[i*3+2] = p.z

    packet = struct.pack("ii6f63f", face_ok, hand_ok, eye_x, eye_y, eye_z, hand_x, hand_y, pinch_dist, *joints)
    sock.sendto(packet, ADDR)
