from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "relay"))
import check_pc
import server

class PCCheck(unittest.TestCase):
    def test_checks_recognition_calls_model_and_plays_reply(self):
        outgoing = server.wave_bytes(bytes(6400))
        startup = {"model_info": {"local": True}}
        answer = {"message": {"content": "I am AXL."}}
        with patch("check_pc.speech", return_value=outgoing), patch(
                "server.speech", side_effect=[b"Please tell me your name.", outgoing]) as voice, patch(
                "server.ollama", side_effect=[startup, answer]) as llm, patch("check_pc.play") as play:
            check_pc.check("local", say=lambda _: None)
            self.assertEqual(llm.call_count, 2)
            self.assertEqual(voice.call_args.args, ("speak", b"I am AXL."))
            play.assert_called_once_with(outgoing)

    def test_stops_for_bad_transcript_or_blank_model(self):
        outgoing = server.wave_bytes(bytes(6400))
        startup = {"model_info": {"local": True}}
        cases = [(b"something else", "Expected", 1),
                 (b"tell me your name", "returned no answer", 2)]
        for transcript, expected, calls in cases:
            with self.subTest(expected=expected), patch("check_pc.speech", return_value=outgoing), patch(
                    "server.speech", return_value=transcript), patch("server.ollama", side_effect=[
                    startup, {"message": {"content": " "}}]) as llm, patch("check_pc.play") as play:
                with self.assertRaisesRegex(ValueError, expected):
                    check_pc.check("local", say=lambda _: None)
                self.assertEqual(llm.call_count, calls)
                play.assert_not_called()
