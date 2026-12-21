"""PC-only check: no microphone, LAN listener, robot, or Wi-Fi credentials."""
import argparse
import base64
import http.client
from pathlib import Path
import re
import subprocess

from server import converse, raw_audio, speech, verified_model, wave_bytes

PROMPT = b"Please tell me your name."
HERE = Path(__file__).resolve().parent

def play(wav):
    subprocess.run(
        ["powershell.exe", "-NoLogo", "-NoProfile", "-NonInteractive",
         "-File", str(HERE / "play-check.ps1")],
        input=base64.b64encode(wav), check=True, timeout=25,
    )

def check(model, say=print):
    verified_model(model)
    say("PASS: installed local Ollama model found.")
    sample = raw_audio(speech("speak", PROMPT))
    say("PASS: Windows made the test WAV.")

    def recognized(transcript):
        words = re.findall(r"[a-z]+", transcript.lower())
        if not all(word in words for word in ("tell", "your", "name")):
            raise ValueError(f"Expected 'Please tell me your name', heard {transcript!r}. Check the installed English recognition and voice settings.")
        say(f"PASS: Windows recognized: {transcript}")

    reply = converse(model, sample, on_transcript=recognized)
    say("PASS: Ollama answered and Windows synthesized the reply.")
    play(wave_bytes(reply))
    say("Playback finished. If you heard AXL answer, your PC voice path works.")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--model", required=True, help="Exact installed local model name from ollama list")
    args = p.parse_args()
    try:
        check(args.model)
    except (OSError, ValueError, EOFError, subprocess.SubprocessError, http.client.HTTPException) as e:
        p.exit(1, f"PC check stopped at the next stage after the last PASS: {e}\n")

if __name__ == "__main__":
    main()
