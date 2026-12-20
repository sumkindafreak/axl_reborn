"""Loopback fixture for the optional Playwright UI smoke test."""
from http.server import ThreadingHTTPServer
from threading import Thread
from serve import Brain, StudioServer
from test_studio import MockOllama

with ThreadingHTTPServer(("127.0.0.1", 0), MockOllama) as mock:
    Thread(target=mock.serve_forever, daemon=True).start()
    with StudioServer(0, Brain(f"http://127.0.0.1:{mock.server_port}")) as studio:
        print(studio.origin, flush=True)
        studio.serve_forever()
