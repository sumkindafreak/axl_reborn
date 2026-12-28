import base64
import contextlib
import io
import json
import tempfile
import unittest
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from unittest.mock import patch, MagicMock

import vision_probe as v

JPEG = b"\xff\xd8sample\xff\xd9"  # Transport boundary fixture, not a decodable photo.
TAG = {"name": v.MODEL, "digest": v.DIGEST_PREFIX + "0" * 52, "size": 1_700_000_000}

class BenchTests(unittest.TestCase):
    def test_model_check(self):
        for tags in ([], [{"name": v.MODEL, "digest": "f"*64, "size": 1_700_000_000}],
                     [{**TAG, "remote_host": "example.test"}], [{**TAG, "size": 0}]):
            with patch.object(v, "local_json", return_value={"models": tags}), self.assertRaises(v.BenchError):
                v.check_local_model()
        with patch.object(v, "local_json", return_value={"models":[TAG]}):
            v.check_local_model()

    def test_jpeg_guard_and_disk(self):
        self.assertEqual(v.validate_jpeg(JPEG), JPEG)
        for bad in (b"", b"wrong", JPEG[:-1], b"\xff\xd8" + b"x"*v.MAX_IMAGE + b"\xff\xd9"):
            with self.assertRaises(v.BenchError): v.validate_jpeg(bad)
        with tempfile.TemporaryDirectory() as d:
            f=Path(d)/"frame.jpg";f.write_bytes(JPEG)
            self.assertEqual(v.read_image(f), JPEG)
            with self.assertRaises(v.BenchError): v.read_image(f.with_name("missing.jpg"))
            self.assertEqual(list(Path(d).iterdir()),[f])

    def test_frame_and_inference_payload(self):
        with patch.object(v, "request", return_value=JPEG) as r:
            self.assertEqual(v.get_camera_frame(),JPEG)
            r.assert_called_once_with("192.168.4.1",80,"/frame",v.MAX_IMAGE,15,expected="image/jpeg")
        with patch.object(v, "local_json", return_value={"done":True,"response":"A mug.\x1b"}) as j:
            self.assertEqual(v.analyse(JPEG,"What is visible?"),"A mug.")
            path,payload=j.call_args.args
            self.assertEqual(path,"/api/generate")
            self.assertEqual(payload["model"],v.MODEL)
            self.assertEqual(base64.b64decode(payload["images"][0]),JPEG)
            self.assertFalse(payload["stream"]);self.assertEqual(payload["keep_alive"],0)
            self.assertNotIn("tools",payload)
        for result in ({"done":False,"response":"partial"},{"done":True,"response":"  "},{}):
            with patch.object(v,"local_json",return_value=result),self.assertRaises(v.BenchError):
                v.analyse(JPEG,"Describe")

    def test_transport(self):
        for status,ctype,length,data,ok in (
            (200,"image/jpeg",str(len(JPEG)),JPEG,True),
            (302,"image/jpeg",str(len(JPEG)),JPEG,False),
            (429,"text/plain","0",b"",False),
            (200,"text/html",str(len(JPEG)),JPEG,False),
            (200,"image/jpeg",str(v.MAX_IMAGE+1),JPEG,False),
            (200,"image/jpeg","bad",JPEG,False),
            (200,"image/jpeg","99",JPEG,False),
            (200,"image/jpeg",None,b"x"*(v.MAX_IMAGE+1),False)):
            with patch.object(v.http.client,"HTTPConnection") as factory:
                conn=factory.return_value
                res=conn.getresponse.return_value.__enter__.return_value
                res.status=status
                res.getheader.side_effect=lambda name, default=None: {"Content-Type":ctype,"Content-Length":length}.get(name,default)
                res.read.return_value=data
                if ok: self.assertEqual(v.get_camera_frame(),JPEG)
                else:
                    with self.assertRaises(v.BenchError): v.get_camera_frame()
                factory.assert_called_once_with("192.168.4.1",80,timeout=15)
                conn.request.assert_called_once();conn.close.assert_called_once()
        with patch.object(v,"request",return_value=b"not json"),self.assertRaises(v.BenchError):
            v.local_json("/api/tags")

    def test_cli_no_capture_until_model_ready(self):
        with patch.object(v,"check_local_model",side_effect=v.BenchError("missing")),patch.object(v,"get_camera_frame") as camera,contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(v.main(["--camera"]),1)
            camera.assert_not_called()
        with patch.object(v,"check_local_model"),patch.object(v,"get_camera_frame") as camera,contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(v.main(["--check"]),0);camera.assert_not_called()
        with patch.object(v,"check_local_model"),patch.object(v,"get_camera_frame",return_value=JPEG) as camera,patch.object(v,"analyse",return_value="A mug.") as analyse,contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(v.main(["--camera"]),0);camera.assert_called_once();analyse.assert_called_once()

    def test_real_loopback_http_cli(self):
        requests=[]
        class Handler(BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass
            def send_json(self, obj):
                raw=json.dumps(obj).encode()
                self.send_response(200)
                self.send_header("Content-Type","application/json")
                self.send_header("Content-Length",str(len(raw)))
                self.end_headers()
                self.wfile.write(raw)
            def do_GET(self):
                requests.append((self.path,None))
                self.send_json({"models":[TAG]})
            def do_POST(self):
                payload=json.loads(self.rfile.read(int(self.headers["Content-Length"])))
                requests.append((self.path,payload))
                self.send_json({"done":True,"response":"Mock description."})
        with HTTPServer(("127.0.0.1",0), Handler) as server:
            thread=threading.Thread(target=server.serve_forever,daemon=True)
            thread.start()
            try:
                with tempfile.TemporaryDirectory() as directory:
                    frame=Path(directory)/"test.jpg";frame.write_bytes(JPEG)
                    out=io.StringIO()
                    with patch.object(v,"OLLAMA_PORT",server.server_port),contextlib.redirect_stdout(out):
                        self.assertEqual(v.main(["--image",str(frame)]),0)
                    self.assertIn("Mock description.",out.getvalue())
                    self.assertEqual(list(Path(directory).iterdir()),[frame])
                self.assertEqual([p for p,_ in requests],["/api/tags","/api/generate"])
                self.assertEqual(base64.b64decode(requests[1][1]["images"][0]),JPEG)
            finally:
                server.shutdown()
                thread.join(timeout=2)

if __name__=="__main__":
    unittest.main()
