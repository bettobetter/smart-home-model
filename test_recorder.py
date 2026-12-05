import importlib.util
import sys
from datetime import datetime, timezone, timedelta
from pathlib import Path
import tempfile
import threading
import time
import unittest
from unittest import mock
import contextlib
import io
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

sys.path.insert(0,str(Path(__file__).parents[1]/'pc'))
spec=importlib.util.spec_from_file_location('recorder',Path(__file__).parents[1]/'pc'/'recorder.py')
r=importlib.util.module_from_spec(spec);spec.loader.exec_module(r)

class RecorderTests(unittest.TestCase):
    def test_vscode_defaults_and_fps_measurement(self):
        import json,cv2,numpy as np
        a=r.arguments([])
        self.assertEqual((a.transport,a.hours,a.fps),('snapshot',0,24))
        self.assertEqual(a.output,Path(r.__file__).resolve().parent/'recordings')
        config=json.loads((Path(r.__file__).parent/'.vscode'/'launch.json').read_text())
        launch=config['configurations'][0]
        self.assertEqual(launch['console'],'integratedTerminal')
        self.assertIn('snapshot',launch['args']);self.assertIn('24',launch['args'])
        receiver=r.Receiver('http://host:81/stream','admin','test',threading.Event(),cv2,np)
        receiver.frame_times.extend([10,10.25,10.5,10.75,11])
        self.assertEqual(receiver.measured_fps(11),4)
        self.assertEqual(receiver.measured_fps(14),0)

    def test_mp4_final_name_only_after_close(self):
        import cv2,numpy as np
        from video_writer import MP4SegmentWriter
        with tempfile.TemporaryDirectory() as directory:
            target=Path(directory)/'segment.mp4'
            writer=MP4SegmentWriter(target,5,(640,480))
            frame=np.full((480,640,3),100,np.uint8)
            for _ in range(5):writer.write(frame)
            self.assertFalse(target.exists())
            writer.release();writer.release()
            self.assertTrue(target.exists());self.assertFalse(writer.partial.exists())
            self.assertIn(b'avc1',target.read_bytes())
            cap=cv2.VideoCapture(str(target));n=0
            while cap.read()[0]:n+=1
            cap.release();self.assertEqual(n,5)

    def test_snapshot_and_auto_transports(self):
        import cv2,numpy as np,urllib.error
        image=np.full((240,320,3),120,np.uint8);ok,jpg=cv2.imencode('.jpg',image);self.assertTrue(ok)
        for mode in ['snapshot','auto']:
            event=threading.Event()
            class FastStop:
                def is_set(self):return event.is_set()
                def wait(self,t):return event.is_set()
            calls=[]
            class Response:
                headers={'Content-Type':'image/jpeg'}
                def __enter__(self):return self
                def __exit__(self,*args):event.set()
                def read(self,n):return jpg.tobytes()
            class Opener:
                def open(self,req,timeout):
                    calls.append(req.full_url)
                    self_auth=req.get_header('Authorization');assert self_auth=='Basic YWRtaW46dGVzdA=='
                    if ':81/' in req.full_url:raise urllib.error.URLError(TimeoutError())
                    return Response()
            receiver=r.Receiver('http://192.168.4.1:81/stream','admin','test',FastStop(),cv2,np,mode,5)
            receiver.opener=Opener();receiver.run()
            self.assertIsNotNone(receiver.snapshot()[0]);self.assertEqual(calls[-1],'http://192.168.4.1/capture')
            self.assertEqual(len(calls),1 if mode=='snapshot' else 3)

    def test_connection_error_details(self):
        import urllib.error
        self.assertIn('timed out',r.connection_error(urllib.error.URLError(TimeoutError())))
        self.assertIn('WEB_USER/WEB_PASSWORD',r.connection_error(urllib.error.HTTPError('http://host',401,'Unauthorized',{},None)))
        self.assertIn('code 111',r.connection_error(urllib.error.URLError(ConnectionRefusedError(111,'refused'))))

    def test_main_short_recording(self):
        import cv2,numpy as np
        class FakeReceiver:
            def __init__(self,*args):self.image=np.full((240,320,3),100,np.uint8)
            def start(self):pass
            def join(self,**kwargs):pass
            def snapshot(self):return self.image,time.monotonic(),datetime.now(timezone.utc),''
        with tempfile.TemporaryDirectory() as directory:
            with mock.patch.object(r,'Receiver',FakeReceiver),mock.patch.object(r.getpass,'getpass',return_value='test'):
                code=r.main(['--output',directory,'--hours','0.0002','--fps','5','--min-free-gb','0','--no-preview'])
            self.assertEqual(code,0)
            videos=list(Path(directory).glob('*/*.mp4'));self.assertEqual(len(videos),1)
            self.assertFalse(list(Path(directory).glob('*/*.recording.mp4')))
            self.assertTrue(videos[0].with_suffix('.csv').exists())
            cap=cv2.VideoCapture(str(videos[0]));self.assertTrue(cap.read()[0]);cap.release()
            # File handlers must be closed before Windows removes the temp folder.
            for handler in list(r.logging.getLogger().handlers):
                handler.close();r.logging.getLogger().removeHandler(handler)

    def test_chunk_boundaries(self):
        p=r.JpegParser();self.assertEqual(p.feed(b'header\xff'),[])
        self.assertEqual(p.feed(b'\xd8abc\xff'),[])
        self.assertEqual(p.feed(b'\xd9\r\n\xff\xd8def\xff\xd9'),[b'\xff\xd8abc\xff\xd9',b'\xff\xd8def\xff\xd9'])

    def test_parser_bound(self):
        p=r.JpegParser(10);self.assertEqual(p.feed(b'\xff\xd8'+b'x'*100),[])
        self.assertLessEqual(len(p.buffer),10)

    def test_segment_and_midnight(self):
        tz=timezone(timedelta(hours=7));a=datetime(2026,12,3,23,59,59,tzinfo=tz)
        b=a+timedelta(seconds=1)
        self.assertNotEqual(r.recording_key(a,600),r.recording_key(b,600))
        self.assertEqual(r.recording_key(a.replace(hour=1,minute=1),600),r.recording_key(a.replace(hour=1,minute=9),600))

    def test_invalid_options(self):
        with contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit):r.arguments(['--fps','0'])
            with self.assertRaises(SystemExit):r.arguments(['--host','user:password@server'])

    def test_mjpeg_http_and_video(self):
        import cv2,numpy as np
        image=np.zeros((240,320,3),np.uint8);image[:,:,1]=180
        ok,jpg=cv2.imencode('.jpg',image);self.assertTrue(ok);payload=jpg.tobytes()
        class Handler(BaseHTTPRequestHandler):
            def do_GET(self):
                if self.headers.get('Authorization')!='Basic YWRtaW46dGVzdA==':
                    self.send_response(401);self.end_headers();return
                self.send_response(200);self.send_header('Content-Type','multipart/x-mixed-replace; boundary=test');self.end_headers()
                try:
                    for _ in range(10):
                        self.wfile.write(b'--test\r\nContent-Type: image/jpeg\r\n\r\n'+payload+b'\r\n');self.wfile.flush();time.sleep(.05)
                except OSError:pass
            def log_message(self,*args):pass
        server=ThreadingHTTPServer(('127.0.0.1',0),Handler)
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        stop=threading.Event();receiver=r.Receiver(f'http://127.0.0.1:{server.server_port}/stream','admin','test',stop,cv2,np)
        receiver.start()
        try:
            until=time.monotonic()+3
            while receiver.snapshot()[0] is None and time.monotonic()<until:time.sleep(.02)
            snapshot=receiver.snapshot();self.assertIsNotNone(snapshot[0])
            frame,valid,age=r.make_frame(cv2,np,snapshot,time.monotonic(),datetime.now(timezone.utc),640,480,2)
            self.assertTrue(valid)
            gap,valid,age=r.make_frame(cv2,np,snapshot,snapshot[1]+3,datetime.now(timezone.utc),640,480,2)
            self.assertFalse(valid)
            with tempfile.TemporaryDirectory() as directory:
                path=Path(directory)/'test.avi';writer=cv2.VideoWriter(str(path),cv2.VideoWriter_fourcc(*'MJPG'),5,(640,480))
                self.assertTrue(writer.isOpened())
                for f in [frame,frame,gap,gap]:writer.write(f)
                writer.release();capture=cv2.VideoCapture(str(path));count=0
                while capture.read()[0]:count+=1
                capture.release();self.assertEqual(count,4)
        finally:
            stop.set();receiver.join(timeout=3);server.shutdown();server.server_close();thread.join(timeout=2)

if __name__=='__main__':unittest.main(verbosity=2)
