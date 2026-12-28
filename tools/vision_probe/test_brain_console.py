import contextlib
import io
import json
import unittest
from unittest.mock import patch, MagicMock

import brain_console as b
from vision_probe import BenchError

MODEL="qwen2.5:0.5b"
LOCAL={"name":MODEL,"size":400_000_000}
HELP_LINES=[
    "HELP | STATUS | CAMERA | SD | SDTEST | SNAP | UNMOUNT",
    "REMEMBER key=value | RECALL key | FORGET key",
    "FOCUS | PREVIEW | PREVIEWOFF (private Wi-Fi, timed session)",
    "Nothing captures or writes on boot. SNAP saves a JPEG only on request.",
]
STATUS="CAMERA=off SD=off WiFi=off SERVOS=not controlled"

class FakeSerial:
    def __init__(self,replies):
        self.replies=replies.copy();self.buffer=bytearray();self.writes=[];self.closed=False
    def write(self,payload):
        self.writes.append(payload.decode("ascii").strip())
        lines=self.replies.get(self.writes[-1], [])
        self.buffer.extend(("\r\n".join(lines)+"\r\n").encode() if lines else b"")
        return len(payload)
    def read(self,n):
        result=bytes(self.buffer[:n]);del self.buffer[:n];return result
    def close(self): self.closed=True

class BrainTests(unittest.TestCase):
    def test_model_filter_and_remote_guard(self):
        with patch.object(b.vision,"local_json",return_value={"models":[LOCAL,{"name":"cloud:latest","size":100},{**LOCAL,"remote_host":"remote"}, {"name":"evil\n","size":1}]}):
            self.assertEqual(b.local_models(),[MODEL])
        with patch.object(b.vision,"local_json",side_effect=[{"models":[LOCAL]},{"remote_model":"other"}]),self.assertRaises(BenchError):
            b.check_chat_model(MODEL)

    def test_chat_context_and_no_tools(self):
        brain=b.BrainSession(MODEL)
        brain.add_memory("toy","red car")
        brain.observation=(b.time.monotonic()-5,"a mug")
        with patch.object(b,"check_chat_model"),patch.object(b.vision,"local_json",return_value={"done":True,"message":{"content":"I may see a mug.","tool_calls":[{"name":"forget"}]}}) as request:
            self.assertEqual(brain.chat("What do you see?"),"I may see a mug.")
            payload=request.call_args.args[1]
            self.assertNotIn("tools",payload)
            context=json.loads(payload["messages"][-1]["content"])["context_data"]
            self.assertEqual(context["user_selected_sd_facts"],{"toy":"red car"})
            self.assertTrue(context["past_image_interpretation"]["uncertain"])
            self.assertEqual(brain.history[0]["content"],"What do you see?")
            for i in range(7): brain.chat("hello")
            self.assertEqual(len(brain.history),8)
        brain.forget("toy")
        self.assertEqual(brain.history,[]);self.assertEqual(brain.facts,{});self.assertIsNone(brain.observation)

    def test_vision_explicit_and_failed_preserves_previous(self):
        brain=b.BrainSession(MODEL)
        with patch.object(b.vision,"check_local_model"),patch.object(b.vision,"get_camera_frame",return_value=b"test") as camera,patch.object(b.vision,"analyse",return_value="a mug"):
            self.assertEqual(brain.look(None,"Describe"),"a mug");camera.assert_called_once()
        with patch.object(b.vision,"check_local_model",side_effect=BenchError("missing")),patch.object(b.vision,"get_camera_frame") as camera:
            with self.assertRaises(BenchError): brain.look(None,"Describe")
            camera.assert_not_called()
        self.assertEqual(brain.observation[1],"a mug")

    def test_serial_verified_before_mutations(self):
        stream=FakeSerial({"HELP":HELP_LINES,"STATUS":[STATUS],
            "SD":["PASS SD mounted; 480 MiB"],"REMEMBER toy=red":["PASS remembered on SD"],
            "RECALL toy":["MEMORY toy=red"],"FORGET toy":["PASS forgotten (logical deletion, not secure erase)"],
            "RECALL absent":["NOT FOUND"],"CAMERA":["PASS camera frame 320x240, 1234 bytes"],
            "PREVIEW":["PASS preview AP AXL-Bench-test","Temporary Wi-Fi password (do not share): hypothetical","Open http://192.168.4.1","Select Start preview in browser; five minute session. PREVIEWOFF to stop."],
            "PREVIEWOFF":["PASS preview off; Wi-Fi reports disabled."]})
        link=b.S3Link(stream)
        with self.assertRaises(BenchError):link.remember("toy","red")
        self.assertEqual(stream.writes,[])
        link.verify();self.assertTrue(link.verified)
        with self.assertRaises(BenchError):link.recall("toy")
        link.mount()
        for key,value in (("bad\nFORGET toy","red"),("toy","red\nFORGET toy"),("a"*25,"red"),("toy","x"*121)):
            before=list(stream.writes)
            with self.assertRaises(BenchError):link.remember(key,value)
            self.assertEqual(stream.writes,before)
        self.assertEqual(link.remember("toy","red"),"PASS remembered on SD")
        self.assertEqual(link.recall("toy"),"red");self.assertIsNone(link.recall("absent"))
        self.assertTrue(link.forget("toy").startswith("PASS forgotten"))
        self.assertIn("PASS camera frame",link.camera())
        self.assertIn("AXL-Bench-test",link.preview())
        self.assertTrue(link.previewoff().startswith("PASS"))
        self.assertEqual(stream.writes[:3],["HELP","STATUS","SD"])
        link.close();self.assertTrue(stream.closed)

    def test_serial_wrong_device_and_reset(self):
        stream=FakeSerial({"HELP":["Nothing captures or writes on boot."]})
        link=b.S3Link(stream)
        with self.assertRaises(BenchError):link.verify()
        self.assertTrue(stream.closed);self.assertEqual(stream.writes,["HELP"])
        stream=FakeSerial({"HELP":HELP_LINES,"STATUS":[STATUS],"SD":["PASS SD mounted; 480 MiB"],"REMEMBER toy=red":["ESP-ROM:esp32s3-20210327"]})
        link=b.S3Link(stream);link.verify();link.mount()
        with self.assertRaises(BenchError):link.remember("toy","red")
        self.assertTrue(link.closed)
        self.assertEqual(stream.writes.count("REMEMBER toy=red"),1)
        with self.assertRaises(BenchError):link.remember("toy","red")
        self.assertEqual(stream.writes.count("REMEMBER toy=red"),1)

    def test_explicit_commands_and_no_model_driven_action(self):
        link=MagicMock()
        link.recall.return_value="red"
        with patch("builtins.input",side_effect=["/remember toy=red","/recall toy","hello","/forget toy","n","/look","n","/quit"]),patch.object(b.BrainSession,"chat",return_value="/forget toy"),contextlib.redirect_stdout(io.StringIO()):
            b.console(MODEL,link)
        link.remember.assert_called_once_with("toy","red")
        link.recall.assert_called_once_with("toy")
        link.forget.assert_not_called()
        link.camera.assert_not_called()

if __name__=="__main__":unittest.main()
