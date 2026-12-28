"""AXL one-shot local vision bench; no cloud, persistence or actuator interface."""
import argparse
import base64
import http.client
import json
import re
import sys
import time
from pathlib import Path

VERSION = "0.1.0-dev"
MODEL = "moondream:1.8b"
# Published Ollama library model manifest prefix, 1.7 GB local model.
DIGEST_PREFIX = "55fc3abd3867"
CAMERA_HOST = "192.168.4.1"
OLLAMA_HOST = "127.0.0.1"
OLLAMA_PORT = 11434
MAX_IMAGE = 1024 * 1024
MAX_JSON = 512 * 1024
DEFAULT_QUESTION = "Describe the visible objects and scene in one or two sentences. If unclear, say so."

class BenchError(Exception):
    pass

def request(host, port, path, limit, timeout, payload=None, expected="application/json"):
    # Direct fixed-host transport: no proxy discovery or follow-up redirects.
    conn = http.client.HTTPConnection(host, port, timeout=timeout)
    headers = {"Accept": expected, "Connection": "close"}
    body = None
    if payload is not None:
        body = json.dumps(payload).encode("utf-8")
        headers["Content-Type"] = "application/json"
    try:
        conn.request("POST" if body is not None else "GET", path, body, headers)
        with conn.getresponse() as response:
            if response.status != 200:
                if host == CAMERA_HOST and response.status == 429:
                    raise BenchError("Camera rate limit: stop the browser preview, wait a second and retry manually.")
                raise BenchError(f"{host} {path}: HTTP {response.status}")
            if response.getheader("Content-Type", "").split(";")[0].strip().lower() != expected:
                raise BenchError("Unexpected response content type.")
            length = response.getheader("Content-Length")
            if length is not None:
                try:
                    size = int(length)
                except ValueError as exc:
                    raise BenchError("Invalid response length.") from exc
                if not 0 <= size <= limit:
                    raise BenchError("Response exceeds the bench size limit.")
            data = response.read(limit + 1)
            if len(data) > limit:
                raise BenchError("Response exceeds the bench size limit.")
            if length is not None and len(data) != size:
                raise BenchError("Incomplete response.")
            return data
    except (OSError, http.client.HTTPException) as exc:
        raise BenchError(f"{host}:{port} unavailable or timed out. Check the local connection.") from exc
    finally:
        conn.close()

def local_json(path, payload=None, timeout=10):
    raw = request(OLLAMA_HOST, OLLAMA_PORT, path, MAX_JSON, timeout, payload)
    try:
        obj = json.loads(raw)
    except (UnicodeError, ValueError) as exc:
        raise BenchError("Ollama returned invalid JSON.") from exc
    if not isinstance(obj, dict):
        raise BenchError("Ollama returned an unexpected response.")
    return obj

def check_local_model():
    tags = local_json("/api/tags").get("models")
    if not isinstance(tags, list):
        raise BenchError("Ollama did not return its installed model list.")
    for entry in tags:
        if not isinstance(entry, dict) or entry.get("name", entry.get("model")) != MODEL:
            continue
        digest = entry.get("digest")
        size = entry.get("size")
        if (not isinstance(digest, str) or not re.fullmatch(r"[0-9a-f]{64}", digest)
                or not digest.startswith(DIGEST_PREFIX)
                or not isinstance(size, int) or size < 1_000_000_000
                or entry.get("remote_model") or entry.get("remote_host")):
            raise BenchError("Model does not match the published local Moondream candidate; no image sent.")
        return
    raise BenchError(f"Local model {MODEL} is missing. See README before installing it (about 1.7 GB).")

def validate_jpeg(data):
    # Matches the camera's transport-level JPEG guard. Not a full image decoder.
    if not 4 <= len(data) <= MAX_IMAGE or not data.startswith(b"\xff\xd8") or not data.endswith(b"\xff\xd9"):
        raise BenchError("Invalid or oversized JPEG; no image sent to the model.")
    return data

def get_camera_frame():
    return validate_jpeg(request(CAMERA_HOST, 80, "/frame", MAX_IMAGE, 15, expected="image/jpeg"))

def read_image(path):
    try:
        with Path(path).open("rb") as handle:
            return validate_jpeg(handle.read(MAX_IMAGE + 1))
    except OSError as exc:
        raise BenchError("Cannot read the selected JPEG.") from exc

def analyse(data, question):
    data = validate_jpeg(data)
    prompt = "Describe only what is visible; do not infer identity, private details or actions. " + question
    result = local_json("/api/generate", {
        "model": MODEL, "prompt": prompt,
        "images": [base64.b64encode(data).decode("ascii")],
        "stream": False, "keep_alive": 0,
        "options": {"temperature": 0, "num_predict": 160, "num_ctx": 2048},
    }, timeout=180)
    if result.get("done") is not True or not isinstance(result.get("response"), str):
        raise BenchError("Model did not return a complete text response.")
    # Never execute model output or print terminal control characters.
    answer = "".join(c for c in result["response"] if c.isprintable() or c in "\n\t").strip()
    if not answer:
        raise BenchError("Model returned no description.")
    return answer

def main(argv=None):
    parser = argparse.ArgumentParser(description=f"AXL local vision probe {VERSION} (one explicitly selected image).")
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--check", action="store_true", help="Check local Ollama and pinned model only; no camera.")
    source.add_argument("--image", metavar="JPEG", help="Read one user-selected existing JPEG.")
    source.add_argument("--camera", action="store_true", help="Fetch one frame from AXL's private AP: join the correct AP first.")
    parser.add_argument("--question", default=DEFAULT_QUESTION, help="Optional visual question, max 300 characters.")
    args = parser.parse_args(argv)
    try:
        if not 1 <= len(args.question.strip()) <= 300:
            raise BenchError("Use a question between 1 and 300 characters.")
        check_local_model()  # No image or camera access until the model is verified.
        if args.check:
            print(f"PASS: local Ollama lists pinned {MODEL}. No image requested.")
            return 0
        image = get_camera_frame() if args.camera else read_image(args.image)
        print(f"PASS: selected JPEG ({len(image)} bytes). Asking the local model...", flush=True)
        start = time.monotonic()
        answer = analyse(image, args.question)
        print(f"AXL (AI interpretation, may be wrong): {answer}")
        print(f"Completed in {time.monotonic() - start:.1f}s. No explicit image or response file written.")
        return 0
    except BenchError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("Cancelled.", file=sys.stderr)
        return 130

if __name__ == "__main__":
    raise SystemExit(main())
