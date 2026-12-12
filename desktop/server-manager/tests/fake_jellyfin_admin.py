#!/usr/bin/env python3
"""Tiny stand-in for the Jellyfin admin API, for tests and screenshots.

Accepts the API key "test-key". Prints "PORT <n>" once listening.
Usage: fake_jellyfin_admin.py [port]
"""
import json
import re
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

KEY = "test-key"
STATE = {"scan_polls": -1, "restarts": 0}
TICKS = 10_000_000

SESSIONS = [
    {"Id": "s1", "UserName": "hause", "Client": "Wave Culture Media", "DeviceName": "Living Room CM5",
     "NowPlayingItem": {"Name": "Pilot", "Type": "Episode", "SeriesName": "Wave Culture TV",
                        "ParentIndexNumber": 3, "IndexNumber": 6, "RunTimeTicks": 1800 * TICKS},
     "PlayState": {"PositionTicks": 600 * TICKS, "IsPaused": False, "PlayMethod": "DirectPlay"}},
    {"Id": "s2", "UserName": "guest", "Client": "Jellyfin Web", "DeviceName": "Chrome",
     "NowPlayingItem": {"Name": "True Colors", "Type": "Movie", "ProductionYear": 2025, "RunTimeTicks": 5400 * TICKS},
     "PlayState": {"PositionTicks": 4000 * TICKS, "IsPaused": True, "PlayMethod": "Transcode"},
     "TranscodingInfo": {"TranscodeReasons": ["VideoCodecNotSupported"]}},
    {"Id": "s3", "UserName": "hause", "Client": "Jellyfin Android", "DeviceName": "Phone"},
]


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def authed(self):
        auth = self.headers.get("Authorization", "")
        m = re.search(r'Token="([^"]*)"', auth)
        return m is not None and m.group(1) == KEY

    def send(self, code, body=None, ctype="application/json"):
        data = b"" if body is None else (body if isinstance(body, bytes) else json.dumps(body).encode())
        self.send_response(code)
        if data:
            self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        url = urlparse(self.path)
        if url.path == "/health":
            return self.send(200, b"Healthy", "text/plain")
        if not self.authed():
            return self.send(401)
        if url.path == "/System/Info":
            return self.send(200, {"ServerName": "WaveServer", "Version": "10.11.5",
                                   "OperatingSystemDisplayName": "Windows 11", "HasPendingRestart": False,
                                   "HasUpdateAvailable": True, "CanSelfRestart": True,
                                   "LocalAddress": "http://192.168.1.20:8096"})
        if url.path == "/Sessions":
            return self.send(200, SESSIONS)
        if url.path == "/ScheduledTasks":
            running = STATE["scan_polls"] >= 0
            if running:
                STATE["scan_polls"] += 1
                if STATE["scan_polls"] > 2:
                    STATE["scan_polls"] = -1
            task = {"Key": "RefreshLibrary", "Name": "Scan Media Library",
                    "State": "Running" if running else "Idle"}
            if running:
                task["CurrentProgressPercentage"] = 40.0
            return self.send(200, [task, {"Key": "CleanCache", "State": "Idle"}])
        if url.path == "/Library/VirtualFolders":
            return self.send(200, [
                {"Name": "Shows", "CollectionType": "tvshows", "Locations": ["/srv/media/shows"]},
                {"Name": "Movies", "CollectionType": "movies", "Locations": ["/srv/media/movies", "/mnt/b/movies"]},
            ])
        if url.path == "/Items/Counts":
            return self.send(200, {"MovieCount": 212, "SeriesCount": 14, "EpisodeCount": 388, "SongCount": 0})
        if url.path == "/System/Logs":
            return self.send(200, [
                {"Name": "log_20261211.log", "Size": 2048, "DateModified": "2026-12-11T23:59:00Z"},
                {"Name": "log_20261212.log", "Size": 4096, "DateModified": "2026-12-12T07:00:00Z"},
            ])
        if url.path == "/System/Logs/Log":
            name = parse_qs(url.query).get("name", [""])[0]
            if not name.startswith("log_"):
                return self.send(404)
            text = "\n".join(f"[{name}] line {i}" for i in range(1, 801))
            return self.send(200, text.encode(), "text/plain")
        return self.send(404)

    def do_POST(self):
        url = urlparse(self.path)
        if not self.authed():
            return self.send(401)
        if url.path == "/Library/Refresh":
            STATE["scan_polls"] = 0
            return self.send(204)
        if url.path in ("/System/Restart", "/System/Shutdown"):
            STATE["restarts"] += 1
            return self.send(204)
        return self.send(404)


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 0
    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    print(f"PORT {server.server_address[1]}", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
