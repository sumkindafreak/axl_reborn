"""AXL PTT: private HTTPS -> local speech -> loopback Ollama -> local speech."""
import argparse
import base64
import hmac
import http.client
import io
import ipaddress
import json
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import re
import ssl
import subprocess
import wave

RATE = 16000
MIN_BYTES = 6400
MAX_IN = 320000
MAX_OUT = 640000
AUDIO = "application/vnd.axl.pcm16le"
HERE = Path(__file__).resolve().parent
MODEL_RE = re.compile(r"[a-zA-Z0-9_.:/-]{1,100}\Z")

def wave_bytes(pcm):
    with io.BytesIO() as f:
        with wave.open(f, "wb") as w:
            w.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
            w.writeframes(pcm)
        return f.getvalue()

def raw_audio(data):
    with wave.open(io.BytesIO(data), "rb") as w:
        if (w.getnchannels(), w.getsampwidth(), w.getframerate()) != (1, 2, RATE):
            raise ValueError("Unexpected synthesis format")
        requested = min(w.getnframes(), MAX_OUT // 2)
        out = w.readframes(requested)
        if w.getnframes() > requested or len(out) != requested * 2 or not out:
            raise ValueError("Invalid synthesis length")
        return out

def speech(mode, data):
    proc = subprocess.run(
        ["powershell.exe", "-NoLogo", "-NoProfile", "-NonInteractive",
         "-File", str(HERE / "speech.ps1"), mode],
        input=base64.b64encode(data), stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
        timeout=22, check=True,
    )
    return base64.b64decode(proc.stdout.strip(), validate=True)

def ollama(path, payload, timeout=20):
    conn = http.client.HTTPConnection("127.0.0.1", 11434, timeout)
    try:
        conn.request("POST", path, body=json.dumps(payload), headers={"Content-Type": "application/json"})
        response = conn.getresponse()
        data = response.read(1000001)
        if response.status != 200 or len(data) > 1000000:
            raise ValueError("Local model request failed")
        return json.loads(data)
    finally:
        conn.close()

def verified_model(model):
    if not MODEL_RE.fullmatch(model) or "/" in model or re.search(r"cloud|remote", model, re.I):
        raise ValueError("Use an installed local model name (not cloud or remote)")
    meta = ollama("/api/show", {"model": model}, 5)
    details = meta.get("details") or {}
    if (meta.get("remote_model") or meta.get("remote_host") or
        details.get("remote_model") or details.get("remote_host") or not meta.get("model_info")):
        raise ValueError("Could not verify local model metadata")

def converse(model, pcm, *, on_transcript=None):
    transcript = speech("recognize", wave_bytes(pcm)).decode("utf-8").strip()[:600]
    if on_transcript is not None:
        on_transcript(transcript)
    if not transcript:
        reply = "I didn't catch that. Please try again."
    else:
        result = ollama("/api/chat", {
            "model": model, "stream": False, "think": False,
            "options": {"num_predict": 65, "num_ctx": 2048},
            "messages": [{"role": "system", "content":
                "You are AXL, a friendly animatronic robot. Reply in one or two short plain English sentences, without markup. "
                "You have no access to tools, memory, camera or motors in this mode. Do not claim otherwise."},
                {"role": "user", "content": transcript}]})
        reply = result["message"]["content"].strip()[:220]
        if not reply and on_transcript is not None:
            raise ValueError("The installed model returned no answer.")
        reply = reply or "I couldn't find the words for that."
    return raw_audio(speech("speak", reply.encode("utf-8")))

def make_handler(token, respond):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_args):
            pass

        def setup(self):
            super().setup()
            self.connection.settimeout(4)

        def result(self, code, body=b"", typ="text/plain"):
            self.send_response(code)
            self.send_header("Content-Type", typ)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("Connection", "close")
            self.end_headers()
            self.close_connection = True
            if body:
                self.wfile.write(body)

        def do_POST(self):
            if self.path != "/v1/ptt":
                return self.result(404)
            auth = self.headers.get_all("Authorization", [])
            if len(auth) != 1 or not hmac.compare_digest(auth[0].encode("latin1"), b"Bearer " + token):
                return self.result(401)
            size = self.headers.get_all("Content-Length", [])
            if (self.headers.get_all("Transfer-Encoding") or len(size) != 1 or
                not re.fullmatch(r"[0-9]{1,6}", size[0])):
                return self.result(400)
            if self.headers.get_all("Content-Type", []) != [AUDIO]:
                return self.result(415)
            n = int(size[0])
            if n < MIN_BYTES or n % 2:
                return self.result(400)
            if n > MAX_IN:
                return self.result(413)
            try:
                pcm = self.rfile.read(n)
            except (OSError, TimeoutError):
                return
            if len(pcm) != n:
                return self.result(400)
            try:
                out = respond(pcm)
                if not MIN_BYTES <= len(out) <= MAX_OUT or len(out) % 2:
                    raise ValueError("Invalid audio reply")
            except (subprocess.SubprocessError, ValueError, KeyError, TypeError, OSError, EOFError,
                    http.client.HTTPException, wave.Error):
                print("Turn failed. Check local speech components and Ollama.", flush=True)
                return self.result(503)
            return self.result(200, out, AUDIO)
    return Handler

class Relay(HTTPServer):
    def __init__(self, addr, handler, context):
        self.context = context
        super().__init__(addr, handler)

    def get_request(self):
        sock, address = super().get_request()
        sock.settimeout(4)
        try:
            return self.context.wrap_socket(sock, server_side=True), address
        except OSError:
            sock.close()
            raise

def private_ip(value):
    ip = ipaddress.IPv4Address(value)
    if not any(ip in ipaddress.IPv4Network(net) for net in
               ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")):
        raise ValueError("Use the PC's private IPv4 address")
    return str(ip)

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--bind", required=True, type=private_ip)
    ap.add_argument("--model", required=True)
    ap.add_argument("--settings", type=Path, default=HERE / "private")
    args = ap.parse_args()
    try:
        token = (args.settings / "token.txt").read_bytes().strip()
        if not re.fullmatch(rb"[0-9a-f]{64}", token):
            raise ValueError("Run setup first: invalid token")
        verified_model(args.model)
        # Check that both Windows speech components start before accepting LAN connections.
        probe = speech("probe", b"")
        if probe != b"ok":
            raise ValueError("Missing Windows speech components")
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(args.settings / "server.pem", args.settings / "server-key.pem")
        with Relay((args.bind, 8766), make_handler(token, lambda pcm: converse(args.model, pcm)), context) as server:
            print(f"AXL PTT ready on {args.bind}:8766. Ctrl+C stops it.", flush=True)
            server.serve_forever()
    except KeyboardInterrupt:
        pass
    except (OSError, ValueError, subprocess.SubprocessError, http.client.HTTPException) as e:
        ap.exit(1, f"AXL relay could not start: {e}\n")

if __name__ == "__main__":
    main()
