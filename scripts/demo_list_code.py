"""Prints a sample shared list as the link page passes it to the app: "DAWAYA1:<code>",
percent-encoded, ready for "dawaya://import?l=...". Used by demo-android.sh and demo-ios.sh.

Same format as makeShareText() in src/core/sharelist.cpp: Base64 of Qt's qCompress
(4-byte big-endian length, then zlib) of the list's JSON.
"""
import base64
import json
import struct
import urllib.parse
import zlib

LIST = {"v": 1, "m": [
    {"n": "شراب كحة", "d": "معلقة كبيرة", "t": ["09:00", "21:00"], "w": 127, "c": 5},
    {"n": "بنادول", "d": "قرص واحد", "t": ["08:00", "20:00"], "w": 127},  # already in the demo data
]}

raw = json.dumps(LIST, ensure_ascii=False, separators=(",", ":")).encode()
code = base64.b64encode(struct.pack(">I", len(raw)) + zlib.compress(raw, 9)).decode()
print(urllib.parse.quote("DAWAYA1:" + code, safe=""))
