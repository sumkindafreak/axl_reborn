import contextlib
import http.client
from pathlib import Path
import ssl
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "relay"))
from pair import pair
from server import AUDIO, MIN_BYTES, MAX_IN, Relay, converse, make_handler, raw_audio, wave_bytes, verified_model

class TestRelay(unittest.TestCase):
    def test_pair_and_https(self):
        with tempfile.TemporaryDirectory() as root:
            directory = Path(root) / "keys"
            config = Path(root) / "header.h"
            pair("127.0.0.1", 'Test "WiFi"', 'back\\slash-pass', directory, config)
            token = (directory / "token.txt").read_bytes()
            ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            ctx.load_cert_chain(directory / "server.pem", directory / "server-key.pem")
            client_ctx = ssl.create_default_context(cafile=str(directory / "server.pem"))
            seen = []
            def reply(pcm):
                seen.append(pcm)
                return b'\x01\x02' * (MIN_BYTES // 2)
            with Relay(("127.0.0.1", 0), make_handler(token, reply), ctx) as relay:
                worker = threading.Thread(target=relay.serve_forever, daemon=True)
                worker.start()
                try:
                    def request(body, auth=token, path="/v1/ptt", typ=AUDIO, context=client_ctx, extra=None):
                        conn = http.client.HTTPSConnection("127.0.0.1", relay.server_port, context=context, timeout=3)
                        with contextlib.closing(conn):
                            conn.request("POST", path, body, {"Authorization": b"Bearer " + auth, "Content-Type": typ, **(extra or {})})
                            resp = conn.getresponse()
                            return resp.status, resp.read(), resp.getheader("Content-Type")
                    pcm = b'\x03\x04' * (MIN_BYTES // 2)
                    with self.assertRaises(ssl.SSLCertVerificationError):
                        request(pcm, context=ssl.create_default_context())
                    self.assertEqual(request(pcm, auth=b"bad")[0], 401)
                    self.assertEqual(request(pcm, path="/v1/other")[0], 404)
                    self.assertEqual(request(pcm, typ="audio/wav")[0], 415)
                    self.assertEqual(request(pcm, extra={"Transfer-Encoding": "chunked"})[0], 400)
                    self.assertEqual(request(pcm + b'x')[0], 400)
                    self.assertEqual(request(b'abc')[0], 400)
                    self.assertEqual(request(b"", extra={"Content-Length": str(MAX_IN + 2)})[0], 413)
                    self.assertEqual(request(pcm), (200, b'\x01\x02' * (MIN_BYTES // 2), AUDIO))
                    self.assertEqual(seen, [pcm])
                    self.assertNotIn("back\\slash-pass", config.read_text())
                    with self.assertRaises(ValueError):
                        pair("127.0.0.1", "Test", "somepass", directory, config)
                finally:
                    relay.shutdown()
                    worker.join(3)

    def test_speech_and_local_model_flow(self):
        pcm = b'\x00\x01' * (MIN_BYTES // 2)
        self.assertEqual(raw_audio(wave_bytes(pcm)), pcm)
        with patch("server.speech", side_effect=[b"hello AXL", wave_bytes(pcm)]) as speech, patch(
                "server.ollama", return_value={"message": {"content": "Hello."}}) as model:
            self.assertEqual(converse("local", pcm), pcm)
            self.assertEqual(speech.call_args_list[1].args, ("speak", b"Hello."))
            self.assertEqual(model.call_args.args[1]["messages"][-1]["content"], "hello AXL")
        with patch("server.ollama") as model, patch("server.speech", side_effect=[b"", wave_bytes(pcm)]):
            self.assertEqual(converse("local", pcm), pcm)
            model.assert_not_called()

    def test_reject_remote_model_names_and_metadata(self):
        for model in ("foo-cloud", "library/foo", "remote"):
            with self.assertRaises(ValueError):
                verified_model(model)
        with patch("server.ollama", return_value={"remote_host": "example.invalid", "model_info": {"x": 1}}):
            with self.assertRaises(ValueError):
                verified_model("local")
        with patch("server.ollama", return_value={"model_info": {"x": 1}}):
            verified_model("local")

if __name__ == "__main__":
    unittest.main()
