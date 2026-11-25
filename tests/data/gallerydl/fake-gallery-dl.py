#!/usr/bin/env python3
# A stand-in for gallery-dl in the tests (tst_gallerydl): FAKE_MODE says what
# it does (ok: a.jpg and its .json; two: two files; fail: an error; hang:
# sleeps), FAKE_ARGS a file it records its arguments in, and what its -c and
# --cookies files held, with their permissions, to prove the secrets never
# went on the command line.
import json
import os
import sys
import time

args = sys.argv[1:]
record = {"argv": args}
out = "."
for i, arg in enumerate(args):
    if arg == "-D":
        out = args[i + 1]
    if arg in ("-c", "--cookies"):
        path = args[i + 1]
        key = "config" if arg == "-c" else "cookies"
        with open(path, encoding="utf-8") as f:
            record[key] = {"text": f.read(), "mode": os.stat(path).st_mode & 0o777}
if os.environ.get("FAKE_ARGS"):
    with open(os.environ["FAKE_ARGS"], "w", encoding="utf-8") as f:
        json.dump(record, f)
mode = os.environ.get("FAKE_MODE", "ok")
if mode == "fail":
    print("[gallery-dl][error] ERROR: unsupported URL", file=sys.stderr)
    sys.exit(1)
if mode == "hang":
    time.sleep(60)
os.makedirs(out, exist_ok=True)
names = ["a.jpg", "b.jpg"] if mode == "two" else ["a.jpg"]
for name in names:
    if "--no-download" not in args:
        with open(os.path.join(out, name), "wb") as f:
            f.write(b"\xff\xd8\xff\xd9")
    with open(os.path.join(out, name + ".json"), "w", encoding="utf-8") as f:
        json.dump({"category": "rule34", "id": "1", "tags": "landscape"}, f)
    print(os.path.join(out, name))
