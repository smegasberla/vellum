#!/usr/bin/env python3
"""Minimal CORS & iframe-friendly static server for the Vellum C99 -> WASM live preview."""

import http.server
import os
import socketserver
import sys

MIME_OVERRIDES = {
    ".wasm": "application/wasm",
    ".js":   "application/javascript; charset=utf-8",
    ".html": "text/html; charset=utf-8",
    ".css":  "text/css; charset=utf-8",
    ".otf":  "font/otf",
    ".ttf":  "font/ttf",
    ".svg":  "image/svg+xml",
    ".png":  "image/png",
}


class VellumHandler(http.server.SimpleHTTPRequestHandler):
    def guess_type(self, path):
        _, ext = os.path.splitext(path)
        if ext.lower() in MIME_OVERRIDES:
            return MIME_OVERRIDES[ext.lower()]
        return super().guess_type(path)

    def end_headers(self):
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()


class ReusableTCPServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8080
    web_dir = os.path.dirname(os.path.abspath(__file__))
    os.chdir(web_dir)
    with ReusableTCPServer(("0.0.0.0", port), VellumHandler) as httpd:
        print(f"Vellum UI Studio (C99 -> WASM) listening on http://0.0.0.0:{port}", flush=True)
        httpd.serve_forever()


if __name__ == "__main__":
    main()
