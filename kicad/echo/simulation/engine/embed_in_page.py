"""Put engine.js and model.json into ../echo_listening_test.html.

The page is self-contained: it carries one copy of the fitted model and two copies of the engine (one for the
page itself, one as text for the AudioWorklet). Run this after either file changes:  python embed_in_page.py
"""
import json
import re
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
page_path = here.parent / "echo_listening_test.html"
raw = page_path.read_bytes().decode("utf-8")
uses_crlf = "\r\n" in raw
page = raw.replace("\r\n", "\n")

engine = (here / "engine.js").read_text(encoding="utf-8").replace("\r\n", "\n").strip("\n")
model = json.dumps(json.loads((here / "model.json").read_text(encoding="utf-8")))

START = "// PT2399 echo + Xone:43 X:FX loop"
END = "module.exports = { EchoEngine, Section };\n}"
if not (engine.startswith(START) and engine.endswith(END)):
    sys.exit("engine.js no longer starts and ends as expected; nothing written")

page, engine_copies = re.subn(re.escape(START) + r".*?" + re.escape(END), lambda match: engine, page, flags=re.S)
page, model_copies = re.subn(r"const MODEL = \{.*?\};\n", lambda match: "const MODEL = " + model + ";\n", page, count=1, flags=re.S)
if engine_copies != 2 or model_copies != 1:
    sys.exit(f"expected 2 engine copies and 1 model in the page, found {engine_copies} and {model_copies}; nothing written")

updated = page.replace("\n", "\r\n") if uses_crlf else page
if updated == raw:
    print("page already up to date")
else:
    page_path.write_bytes(updated.encode("utf-8"))
    print(f"updated {page_path.name}: engine x{engine_copies}, model x{model_copies}")
