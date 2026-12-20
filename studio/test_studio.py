"""Local HTTP integration checks. No real model, account, audio or hardware."""
import json
import threading
import unittest
from contextlib import contextmanager
from http.client import HTTPConnection
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from serve import Brain, StudioServer


@contextmanager
def running(server):
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        yield server
    finally:
        server.shutdown()
        server.server_close()
        thread.join()


class MockOllama(BaseHTTPRequestHandler):
    prompts = []
    remote = False
    redirect = False
    def log_message(self, *_):
        pass
    def write(self, value):
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.end_headers()
        self.wfile.write(json.dumps(value).encode())
    def do_GET(self):
        if self.path != "/api/tags":
            return self.send_error(404)
        if type(self).redirect:
            self.send_response(302)
            self.send_header("Location", "/api/redirect-target")
            self.end_headers()
            return
        self.write({"models": [{"name": "axl-test:latest"}, {"name": "too-big:cloud"},
                               {"name": "alias", "remote_host": "external.invalid"}]})
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if self.path == "/api/show":
            return self.write({"remote_model": "upstream"} if type(self).remote else {"details": {}})
        if self.path != "/api/chat":
            return self.send_error(404)
        type(self).prompts.append(body)
        self.write({"message": {"content": "<img src=x onerror=alert(1)> AXL test reply",
                                "tool_calls": [{"function": {"name": "move_servo"}}]}})


def request(studio, method, url, payload=None, origin=None, host=None, mime="application/json"):
    conn = HTTPConnection("127.0.0.1", studio.server_port, timeout=5)
    headers = {"Origin": origin or studio.origin, "Content-Type": mime}
    if host:
        headers["Host"] = host
    try:
        conn.request(method, url, None if payload is None else json.dumps(payload), headers)
        result = conn.getresponse()
        data = result.read()
        return result.status, data, dict(result.getheaders())
    finally:
        conn.close()


class Integration(unittest.TestCase):
    def setUp(self):
        MockOllama.prompts = []
        MockOllama.remote = MockOllama.redirect = False
    def pair(self):
        return running(ThreadingHTTPServer(("127.0.0.1", 0), MockOllama))
    def studio(self, mock):
        return running(StudioServer(0, Brain(f"http://127.0.0.1:{mock.server_port}")))
    def payload(self):
        return {"model": "axl-test:latest", "messages": [{"role": "user", "content": "Morning AXL"}]}
    def test_model_filter_and_redirect(self):
        with self.pair() as mock, self.studio(mock) as axl:
            status, body, _ = request(axl, "GET", "/api/models")
            self.assertEqual(status, 200)
            self.assertEqual(json.loads(body), {"models": ["axl-test:latest"]})
            MockOllama.redirect = True
            self.assertEqual(request(axl, "GET", "/api/models")[0], 503)
    def test_brain_and_no_tool_forwarding(self):
        with self.pair() as mock, self.studio(mock) as axl:
            status, body, _ = request(axl, "POST", "/api/chat", self.payload())
            self.assertEqual(status, 200)
            self.assertEqual(set(json.loads(body)), {"reply"})
            sent, = MockOllama.prompts
            self.assertFalse(sent["stream"])
            self.assertNotIn("tools", sent)
            self.assertEqual([m["role"] for m in sent["messages"]], ["system", "user"])
            self.assertIn("no tool or actuator access", sent["messages"][0]["content"])
    def test_cloud_alias_is_rejected(self):
        with self.pair() as mock, self.studio(mock) as axl:
            MockOllama.remote = True
            self.assertEqual(request(axl, "POST", "/api/chat", self.payload())[0], 422)
            self.assertEqual(MockOllama.prompts, [])
    def test_host_origin_and_routes(self):
        with self.pair() as mock, self.studio(mock) as axl:
            self.assertEqual(request(axl, "POST", "/api/chat", self.payload(), origin="https://other.invalid")[0], 403)
            self.assertEqual(request(axl, "GET", "/api/models", host="other.invalid")[0], 403)
            self.assertEqual(request(axl, "POST", "/api/arm", self.payload())[0], 404)
            self.assertEqual(request(axl, "POST", "/api/chat", self.payload(), mime="text/plain")[0], 415)
            status, body, headers = request(axl, "GET", "/")
            self.assertEqual(status, 200)
            self.assertIn(b"SIMULATION ONLY", body)
            self.assertIn("connect-src 'self'", headers["Content-Security-Policy"])
            self.assertEqual(MockOllama.prompts, [])
    def test_reject_invalid_input_before_model(self):
        with self.pair() as mock, self.studio(mock) as axl:
            invalid = self.payload()
            invalid["messages"][0]["role"] = "system"
            self.assertEqual(request(axl, "POST", "/api/chat", invalid)[0], 400)
            invalid = self.payload()
            invalid["messages"][0]["content"] = "x" * 17000
            self.assertEqual(request(axl, "POST", "/api/chat", invalid)[0], 413)
            invalid = self.payload()
            invalid["model"] = "not-installed"
            self.assertEqual(request(axl, "POST", "/api/chat", invalid)[0], 422)
            self.assertEqual(MockOllama.prompts, [])

if __name__ == "__main__":
    unittest.main()
