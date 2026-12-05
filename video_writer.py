"""H.264 MP4 segments. Final filenames appear only after a clean close."""
from pathlib import Path
import subprocess
import tempfile


class MP4SegmentWriter:
    def __init__(self, target, fps, size):
        try:
            import imageio_ffmpeg
        except ImportError as exc:
            raise RuntimeError('Install encoder: python -m pip install imageio-ffmpeg') from exc
        self.target = Path(target)
        self.partial = self.target.with_name(self.target.stem+'.recording.mp4')
        self.width,self.height = size
        self.frames = 0
        self.closed = False
        self.errors = tempfile.TemporaryFile()
        command = [imageio_ffmpeg.get_ffmpeg_exe(), '-hide_banner', '-loglevel', 'error', '-nostdin',
                   '-y', '-f', 'rawvideo', '-pix_fmt', 'bgr24', '-s', f'{self.width}x{self.height}',
                   '-r', str(fps), '-i', 'pipe:0', '-an', '-c:v', 'libx264', '-preset', 'veryfast',
                   '-crf', '23', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(self.partial)]
        flags = getattr(subprocess,'CREATE_NO_WINDOW',0) | getattr(subprocess,'CREATE_NEW_PROCESS_GROUP',0)
        try:
            self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
                                            stderr=self.errors, creationflags=flags)
        except OSError:
            self.errors.close()
            raise

    def write(self, frame):
        if self.closed:
            raise RuntimeError('MP4 writer is closed')
        if frame.shape != (self.height,self.width,3) or str(frame.dtype) != 'uint8':
            raise ValueError('MP4 frame must be uint8 BGR at configured size')
        try:
            self.process.stdin.write(frame.tobytes())
        except (OSError, BrokenPipeError) as exc:
            raise RuntimeError('H.264 encoder stopped; video segment was not finalized') from exc
        self.frames += 1

    def release(self):
        if self.closed:
            return
        self.closed = True
        close_error = None
        try:
            try:
                self.process.stdin.close()
            except OSError as exc:
                close_error = exc
            try:
                result = self.process.wait(timeout=30)
            except subprocess.TimeoutExpired:
                self.process.kill();self.process.wait()
                raise RuntimeError('Encoder close timed out; .recording.mp4 is incomplete')
            self.errors.seek(0)
            detail = self.errors.read().decode('utf-8',errors='replace')[-1200:]
            if result != 0 or close_error:
                raise RuntimeError(f'Encoder failed ({result}): {detail}')
            if not self.frames:
                raise RuntimeError('No frames were written')
            self.partial.replace(self.target)
        finally:
            self.errors.close()
