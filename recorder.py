"""MJPEG viewer/24-hour recorder. Python 3.10+, pip install opencv-python numpy.
Password is prompted, never embedded in the stream URL. Press Q to stop.
"""
from __future__ import annotations
import argparse
import base64
import csv
from collections import deque
from datetime import datetime, timedelta, timezone
import getpass
import logging
from pathlib import Path
import shutil
import threading
import time
import urllib.error
import urllib.request
import urllib.parse
from video_writer import MP4SegmentWriter


class JpegParser:
    """Bounded parser for JPEG payloads in a multipart MJPEG byte stream."""
    def __init__(self, max_bytes=4_000_000):
        self.buffer = bytearray()
        self.max_bytes = max_bytes

    def feed(self, chunk):
        self.buffer.extend(chunk)
        frames = []
        while True:
            start = self.buffer.find(b'\xff\xd8')
            if start < 0:
                self.buffer[:] = self.buffer[-1:]
                break
            if start:
                del self.buffer[:start]
            end = self.buffer.find(b'\xff\xd9', 2)
            if end < 0:
                if len(self.buffer) > self.max_bytes:
                    self.buffer.clear()
                break
            end += 2
            if end <= self.max_bytes:
                frames.append(bytes(self.buffer[:end]))
            del self.buffer[:end]
        return frames


def recording_key(stamp, segment_seconds):
    """Rotate at local midnight as well as each segment boundary."""
    second = stamp.hour * 3600 + stamp.minute * 60 + stamp.second
    return stamp.strftime('%Y-%m-%d'), second // segment_seconds


def connection_error(exc):
    if isinstance(exc, urllib.error.HTTPError):
        return 'HTTP ' + str(exc.code) + (' - check WEB_USER/WEB_PASSWORD' if exc.code == 401 else '')
    reason = exc.reason if isinstance(exc, urllib.error.URLError) else exc
    if isinstance(reason, (TimeoutError,)):
        return 'Connection timed out - check Wi-Fi, ESP32 IP and close other stream viewers'
    if isinstance(reason, OSError):
        code = getattr(reason, 'winerror', None) or reason.errno
        return f'{type(reason).__name__} (code {code}) - {reason.strerror or "network error"}'
    return type(exc).__name__ + ' - camera endpoint unavailable'


class Receiver(threading.Thread):
    def __init__(self, url, user, password, stop, cv2, np, transport='stream', fps=5):
        super().__init__(daemon=True)
        self.url, self.stop = url, stop
        self.cv2, self.np = cv2, np
        self.auth = 'Basic ' + base64.b64encode(f'{user}:{password}'.encode()).decode()
        # Camera is on the local LAN; never route its request through OS proxies.
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        self.lock = threading.Lock()
        self.frame, self.received, self.wall = None, 0.0, None
        self.last_error = 'Waiting for first frame'
        self.transport = transport
        self.mode = 'snapshot' if transport == 'snapshot' else 'stream'
        self.capture_url = 'http://' + urllib.parse.urlsplit(url).hostname + '/capture'
        self.capture_interval = 1 / fps
        self.frame_times = deque(maxlen=300)

    def publish_jpeg(self, jpg):
        image = self.cv2.imdecode(self.np.frombuffer(jpg, self.np.uint8), self.cv2.IMREAD_COLOR)
        if image is None:
            raise ValueError('Camera returned an invalid JPEG')
        with self.lock:
            self.frame, self.received = image, time.monotonic()
            self.frame_times.append(self.received)
            self.wall, self.last_error = datetime.now(timezone.utc), ''

    def measured_fps(self, now=None):
        now = time.monotonic() if now is None else now
        with self.lock:
            times = [t for t in self.frame_times if now-2 <= t <= now]
        if len(times)<2:
            return 0.0
        elapsed=times[-1]-times[0]
        return (len(times)-1)/elapsed if elapsed>0 else 0.0

    def snapshot(self):
        with self.lock:
            return self.frame, self.received, self.wall, self.last_error

    def run(self):
        stream_failures = 0
        snapshot_connected = False
        while not self.stop.is_set():
            parser = JpegParser()
            try:
                if self.mode == 'snapshot':
                    started = time.monotonic()
                    req = urllib.request.Request(self.capture_url, headers={'Authorization': self.auth, 'Cache-Control': 'no-cache'})
                    with self.opener.open(req, timeout=5) as response:
                        if 'image/jpeg' not in response.headers.get('Content-Type', ''):
                            raise ValueError('Capture endpoint did not return JPEG')
                        jpg = response.read(4_000_001)
                        if len(jpg) > 4_000_000:
                            raise ValueError('Camera image exceeds size limit')
                        self.publish_jpeg(jpg)
                    if not snapshot_connected:
                        logging.info('Camera connected via snapshots on port 80')
                        snapshot_connected = True
                    self.stop.wait(max(0, self.capture_interval - (time.monotonic()-started)))
                    continue
                req = urllib.request.Request(self.url, headers={'Authorization': self.auth})
                with self.opener.open(req, timeout=5) as response:
                    content_type = response.headers.get('Content-Type', '')
                    if 'multipart/x-mixed-replace' not in content_type:
                        raise ValueError('Endpoint is not an MJPEG stream')
                    logging.info('Camera connected')
                    while not self.stop.is_set():
                        chunk = response.read1(16_384)
                        if not chunk:
                            raise ConnectionError('Camera stream closed')
                        for jpg in parser.feed(chunk):
                            self.publish_jpeg(jpg)
                            stream_failures = 0
            except (urllib.error.URLError, OSError, ValueError) as exc:
                # Do not log URL/user/password; HTTP codes are sufficient for auth failures.
                message = connection_error(exc)
                with self.lock:
                    self.last_error = message
                logging.warning('Camera unavailable (%s); retrying', message)
                if self.transport == 'auto' and self.mode == 'stream':
                    stream_failures += 1
                    if stream_failures >= 2 and not (isinstance(exc, urllib.error.HTTPError) and exc.code == 401):
                        self.mode = 'snapshot'
                        logging.warning('Switching to capture endpoint on port 80; motion may be less smooth')
                self.stop.wait(2)


def make_frame(cv2, np, snapshot, now_mono, stamp, width, height, stale_seconds):
    image, received, wall, error = snapshot
    age = now_mono - received if received else float('inf')
    valid = image is not None and age <= stale_seconds
    frame = cv2.resize(image, (width, height)) if valid else np.zeros((height, width, 3), np.uint8)
    if not valid:
        cv2.putText(frame, 'NO SIGNAL - RECORDING GAP', (10, height // 2),
                    cv2.FONT_HERSHEY_SIMPLEX, .47, (0, 140, 255), 1, cv2.LINE_AA)
    label = stamp.strftime('%Y-%m-%d %H:%M:%S %z')
    cv2.rectangle(frame, (0, 0), (width, 48), (0, 0, 0), -1)
    cv2.putText(frame, label, (8, 18), cv2.FONT_HERSHEY_SIMPLEX, .4, (255, 255, 255), 1, cv2.LINE_AA)
    info = f'frame age {age:.1f}s' if valid else (error[:85] or 'camera disconnected or stale')
    cv2.putText(frame, info, (8, 37), cv2.FONT_HERSHEY_SIMPLEX, .4, (255, 255, 255), 1, cv2.LINE_AA)
    return frame, valid, age


def arguments(argv=None):
    p = argparse.ArgumentParser(description='View/record ESP32 camera; H.264 MP4 segments, default 24 hours.')
    p.add_argument('--host', default='192.168.4.1', help='ESP32 IP address only, no URL')
    p.add_argument('--user', default='admin')
    p.add_argument('--transport', choices=['auto', 'stream', 'snapshot'], default='snapshot',
                   help='auto falls back to port 80 snapshots after stream failures')
    p.add_argument('--output', type=Path, default=Path(__file__).resolve().parent/'recordings')
    p.add_argument('--hours', type=float, default=0, help='0 = until manually stopped (default)')
    p.add_argument('--fps', type=float, default=24, help='target capture/recording cadence; input may be slower')
    p.add_argument('--segment-minutes', type=int, default=10)
    p.add_argument('--min-free-gb', type=float, default=1)
    p.add_argument('--stale-seconds', type=float, default=2)
    p.add_argument('--utc-offset', type=float, default=7, help='Vietnam +07:00 by default')
    p.add_argument('--no-preview', action='store_true')
    a = p.parse_args(argv)
    if not (0 < a.fps <= 30 and a.hours >= 0 and a.segment_minutes >= 1 and
            a.min_free_gb >= 0 and a.stale_seconds > 0 and -12 <= a.utc_offset <= 14):
        p.error('Invalid duration, FPS, free-space limit, stale timeout or timezone')
    if not a.host or any(c not in 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-' for c in a.host):
        p.error('--host must be an IPv4 address or hostname without credentials, port or path')
    return a


def preview_stop(cv2,frame):
    title='SmartHome - press Q to stop'
    cv2.imshow(title,frame)
    key=cv2.waitKey(1)&0xFF
    if key in (ord('q'),27):
        return True
    return cv2.getWindowProperty(title,cv2.WND_PROP_VISIBLE)<1


def main(argv=None):
    a = arguments(argv)
    import cv2
    import numpy as np
    password = getpass.getpass('Camera password (WEB_PASSWORD): ')
    a.output.mkdir(parents=True, exist_ok=True)
    logging.basicConfig(level=logging.INFO, format='%(asctime)s %(levelname)s %(message)s', force=True,
                        handlers=[logging.StreamHandler(), logging.FileHandler(a.output/'recorder.log', encoding='utf-8')])
    stop = threading.Event()
    receiver = Receiver(f'http://{a.host}:81/stream', a.user, password, stop, cv2, np, a.transport, a.fps)
    receiver.start()
    writer = None
    current_key = None
    events = None
    tz = timezone(timedelta(hours=a.utc_offset))
    start = next_tick = time.monotonic()
    deadline = start + a.hours * 3600 if a.hours else float('inf')
    last_disk_check = -float('inf')
    count = 0
    exit_code = 0
    last_fps_log = start
    logging.info('Mode=%s, target/file FPS=%g; input JPEG FPS is measured separately', a.transport, a.fps)
    logging.info('Waiting for first camera frame; no video file is created before an image arrives')
    try:
        while time.monotonic() < deadline:
            now = time.monotonic()
            if now < next_tick:
                time.sleep(min(.05, next_tick-now))
                continue
            stamp = datetime.now(tz)
            snapshot = receiver.snapshot()
            if writer is None and snapshot[0] is None:
                if not a.no_preview:
                    waiting,_,_=make_frame(cv2,np,snapshot,now,stamp,640,480,a.stale_seconds)
                    if preview_stop(cv2,waiting):break
                time.sleep(.1)
                next_tick=time.monotonic()
                continue
            if now-last_disk_check >= 5:
                last_disk_check = now
                if shutil.disk_usage(a.output).free < a.min_free_gb * 1_000_000_000:
                    raise RuntimeError('Free disk space below configured limit; recording stopped')
            key = recording_key(stamp, a.segment_minutes*60)
            if key != current_key:
                if writer:
                    writer.release()
                    logging.info('Video ready: %s', target)
                    writer = None
                if events:
                    events.close()
                directory = a.output / key[0]
                directory.mkdir(exist_ok=True)
                stem = stamp.strftime('%H-%M-%S-%f')
                target = directory / (stem+'.mp4')
                writer = MP4SegmentWriter(target, a.fps, (640,480))
                events = (directory/(stem+'.csv')).open('w', newline='', encoding='utf-8')
                csv_writer = csv.writer(events)
                csv_writer.writerow(['frame','recorded_at','camera_valid','camera_age_seconds','received_jpeg_fps'])
                current_key, count = key, 0
                logging.info('Recording %s (open final .mp4 after Video ready)', writer.partial)
            frame, valid, age = make_frame(cv2, np, snapshot, now, stamp, 640, 480, a.stale_seconds)
            incoming_fps = getattr(receiver,'measured_fps',lambda:0.0)()
            cv2.rectangle(frame,(0,48),(640,70),(0,0,0),-1)
            cv2.putText(frame,f'Input JPEG: {incoming_fps:.1f} FPS | File target: {a.fps:g} FPS',
                        (8,63),cv2.FONT_HERSHEY_SIMPLEX,.4,(255,255,255),1,cv2.LINE_AA)
            if now-last_fps_log>=5:
                last_fps_log=now
                logging.info('Received JPEG %.1f FPS; output target %g FPS',incoming_fps,a.fps)
            writer.write(frame)
            csv_writer.writerow([count, stamp.isoformat(), int(valid), round(age, 3) if age != float('inf') else '',round(incoming_fps,2)])
            count += 1
            if count % max(1, int(a.fps*5)) == 0:
                events.flush()
            if not a.no_preview:
                if preview_stop(cv2,frame):
                    break
            # Avoid long catch-up bursts on a slow computer; CSV stores actual timing.
            next_tick = max(next_tick+1/a.fps, time.monotonic())
    except KeyboardInterrupt:
        logging.info('Stopped by user')
    except (OSError, RuntimeError, cv2.error) as exc:
        logging.error('%s', exc)
        exit_code = 1
    finally:
        stop.set()
        if writer:
            try:
                writer.release()
                logging.info('Video ready: %s', target)
            except (OSError, RuntimeError) as exc:
                logging.error('Video not finalized: %s', exc)
                exit_code = 1
        if events:
            events.close()
        if not a.no_preview:
            cv2.destroyAllWindows()
        receiver.join(timeout=6)
        logging.info('Recorder closed')
    return exit_code


if __name__ == '__main__':
    raise SystemExit(main())
