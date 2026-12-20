"""AXL simulation-only Studio. Python 3.9+, standard library only."""
import argparse
import json
import re
import sys
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import BoundedSemaphore
from urllib.error import URLError
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener

ROOT = Path(__file__).resolve().parent
FILES = {"/": ("index.html", "text/html"), "/studio.js": ("studio.js", "text/javascript"),
         "/studio.css": ("studio.css", "text/css")}
PERSONA = (
    "You are AXL, Toby's reawakening InMoov robot, speaking through a simulation. "
    "Be curious, warm, concise and occasionally dryly funny. Use plain spoken English. "
    "Do not claim to see, hear, remember permanently, or move physical hardware. "
    "You have no tool or actuator access. Reply in two or three short sentences."
)
LIMIT = 16000
MAX_REPLY = 1200
MODEL_NAME = re.compile(r"[a-zA-Z0-9][a-zA-Z0-9_.:/-]{0,127}\Z")


class RejectRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class Brain:
    def __init__(self, endpoint="http://127.0.0.1:11434"):
        self.endpoint = endpoint  # main uses the fixed local address; tests inject loopback.
        self.opener = build_opener(ProxyHandler({}), RejectRedirect())

    def request(self, path, payload=None):
        data = None if payload is None else json.dumps(payload).encode("utf-8")
        req = Request(self.endpoint + path, data=data, headers={"Content-Type": "application/json"})
        with self.opener.open(req, timeout=90 if data else 4) as response:
            blob = response.read(1000001)
            if len(blob) > 1000000:
                raise ValueError("Local model response too large.")
        result = json.loads(blob)
        if not isinstance(result, dict):
            raise ValueError("Local model response format was invalid.")
        return result

    def models(self):
        found = self.request("/api/tags").get("models", [])
        if not isinstance(found, list):
            raise ValueError("Local model list was invalid.")
        names = []
        for item in found:
            if not isinstance(item, dict):
                continue
            name = item.get("name")
            if (isinstance(name, str) and MODEL_NAME.fullmatch(name)
                    and not re.search(r"(?:^|[-:/])cloud(?:$|[-:/])", name, re.I)
                    and not item.get("remote_host") and not item.get("remote_model")):
                names.append(name)
        return sorted(set(names))

    def chat(self, model, messages):
        if model not in self.models():
            raise ValueError("Select an installed local model.")
        details = self.request("/api/show", {"model": model})
        if details.get("remote_host") or details.get("remote_model"):
            raise ValueError("Cloud models are not permitted in AXL Studio.")
        # Disable Ollama cloud at the Ollama process level as a second boundary.
        # No tools, URLs, user-defined system prompts, or motion output are accepted.
        result = self.request("/api/chat", {
            "model": model, "stream": False, "think": False,
            "options": {"num_predict": 160, "num_ctx": 2048},
            "messages": [{"role": "system", "content": PERSONA}, *messages],
        })
        message = result.get("message")
        content = message.get("content") if isinstance(message, dict) else None
        if not isinstance(content, str) or not content.strip():
            raise ValueError("AXL received no reply from the local model.")
        # Never return a tool call or any other structured model output.
        return content.strip()[:MAX_REPLY]


def validate(payload):
    if not isinstance(payload, dict) or set(payload) != {"model", "messages"}:
        raise ValueError("Expected a model and a short conversation.")
    model, items = payload["model"], payload["messages"]
    if not isinstance(model, str) or not MODEL_NAME.fullmatch(model):
        raise ValueError("Choose an installed local model.")
    if not isinstance(items, list) or not 1 <= len(items) <= 9 or len(items) % 2 != 1:
        raise ValueError("Conversation must end with a user turn.")
    for i, item in enumerate(items):
        role = "user" if i % 2 == 0 else "assistant"
        if (not isinstance(item, dict) or set(item) != {"role", "content"}
                or item["role"] != role or not isinstance(item["content"], str)
                or not 1 <= len(item["content"].strip()) <= MAX_REPLY):
            raise ValueError("Invalid conversation turn.")
    return model, items


class StudioServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, port, brain):
        super().__init__(("127.0.0.1", port), Handler)
        self.brain = brain
        self.chat_slot = BoundedSemaphore(1)
        self.origin = f"http://127.0.0.1:{self.server_port}"


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass  # No chat transcripts, request bodies, or voice content in logs.

    def response(self, status, data, mime="application/json"):
        blob = data if isinstance(data, bytes) else json.dumps(data).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", mime + "; charset=utf-8")
        self.send_header("Content-Length", str(len(blob)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy",
                         "default-src 'none'; script-src 'self'; style-src 'self'; "
                         "connect-src 'self'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'")
        self.send_header("Permissions-Policy", "camera=(), geolocation=(), serial=(), usb=(), bluetooth=()")
        self.end_headers()
        try:
            self.wfile.write(blob)
        except (BrokenPipeError, ConnectionResetError):
            pass  # Browser quit/interrupted.

    def allowed_host(self):
        return self.headers.get("Host") == self.server.origin.split("://", 1)[1]

    def do_GET(self):
        if not self.allowed_host():
            return self.response(403, {"error": "Open Studio at its printed loopback address."})
        if self.path in FILES:
            name, mime = FILES[self.path]
            return self.response(200, (ROOT / name).read_bytes(), mime)
        if self.path != "/api/models":
            return self.response(404, {"error": "Not found."})
        try:
            return self.response(200, {"models": self.server.brain.models()})
        except (URLError, OSError, ValueError):
            return self.response(503, {"error": "Local Ollama is unavailable. Start it on this PC."})

    def do_POST(self):
        if not self.allowed_host() or self.headers.get("Origin") != self.server.origin:
            return self.response(403, {"error": "Requests must come from this Studio page."})
        if self.path != "/api/chat":
            return self.response(404, {"error": "Not found."})
        if self.headers.get_content_type() != "application/json":
            return self.response(415, {"error": "JSON required."})
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 1 <= size <= LIMIT:
                return self.response(413, {"error": "Conversation request too large or missing."})
            self.connection.settimeout(6)
            model, items = validate(json.loads(self.rfile.read(size)))
        except (ValueError, OSError) as error:
            message = "Invalid conversation." if isinstance(error, json.JSONDecodeError) else str(error)
            return self.response(400, {"error": message})
        if not self.server.chat_slot.acquire(blocking=False):
            return self.response(409, {"error": "AXL's local model is still finishing the previous answer. Try again in a moment."})
        try:
            reply = self.server.brain.chat(model, items)
            return self.response(200, {"reply": reply})
        except ValueError as error:
            return self.response(422, {"error": str(error)})
        except (URLError, OSError):
            return self.response(503, {"error": "Local model unavailable or timed out. Check Ollama and retry."})
        finally:
            self.server.chat_slot.release()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--open", action="store_true", help="open the loopback page in the default browser")
    options = parser.parse_args()
    try:
        with StudioServer(options.port, Brain()) as server:
            print(f"AXL Studio: {server.origin} (simulation only; Ctrl+C to stop)", flush=True)
            if options.open:
                webbrowser.open(server.origin)
            server.serve_forever()
    except KeyboardInterrupt:
        return 0
    except OSError as exc:
        print(f"Could not start Studio: {exc}. Try a different --port.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
