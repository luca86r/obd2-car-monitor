# Puts the setup page into the firmware: joins the files of this folder, compresses them and writes ConfigPage.h in the
# build folder. PlatformIO runs it before each build.
import gzip
import re
from pathlib import Path


def read_page(folder):
    page = (folder / "index.html").read_text("utf-8")
    script = r'<script src="([\w.]+)"></script>'
    return re.sub(script, lambda m: "<script>\n" + (folder / m[1]).read_text("utf-8") + "</script>", page)


def write_header(page, path):
    data = gzip.compress(page.encode("utf-8"), 9, mtime=0)
    lines = [",".join(str(byte) for byte in data[i:i + 32]) for i in range(0, len(data), 32)]
    text = "// Written by web/embed.py\n#pragma once\n\n#include <Arduino.h>\n\n"
    text += "static const uint8_t CONFIG_PAGE[] PROGMEM = {\n" + ",\n".join(lines) + "\n};\n"
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text("utf-8") != text:
        path.write_text(text, "utf-8")


if "Import" in globals():  # run by PlatformIO, and not imported by preview.py
    Import("env")  # noqa: F821
    generated = Path(env.subst("$BUILD_DIR")) / "generated"  # noqa: F821
    write_header(read_page(Path(env.subst("$PROJECT_DIR")) / "web"), generated / "ConfigPage.h")  # noqa: F821
    env.Append(CPPPATH=[str(generated)])  # noqa: F821
