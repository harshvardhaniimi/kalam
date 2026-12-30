#!/usr/bin/env python3
"""Moves Kalam to a newer TinyASR.

    tinyasr/update.py <tinyasr commit> <Hugging Face revision>

Replaces upstream/ with the library at that commit, and rewrites the
revision, sizes, and checksums in kalam/catalogue.c. The library reads only the
pack format it knows, so take both from the same day. Afterwards run
tinyasr/test.sh, and tinyasr/build-macos.sh for the Mac library.
"""

import json
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tarfile

HERE = pathlib.Path(__file__).resolve().parent
LIBRARY = "https://codeload.github.com/dkaraush/tinyasr/tar.gz/"
MODELS = "https://huggingface.co/%sTelegramMessenger/TinyASR/%s"
KEPT = ("Cargo.toml", "LICENSE", "src/", "include/")


def get(url, *options):
    return subprocess.run(["curl", "-fsSL", "--retry", "5", *options, url], check=True, capture_output=True).stdout


def replace_library(commit):
    upstream = HERE / "upstream"
    # The archive holds every model as well (over a gigabyte), so read it as
    # a stream and keep only the code.
    download = subprocess.Popen(["curl", "-fsSL", LIBRARY + commit], stdout=subprocess.PIPE)
    files = {}
    with tarfile.open(fileobj=download.stdout, mode="r|gz") as archive:
        for entry in archive:
            name = entry.name.partition("/")[2]
            if entry.isfile() and name.startswith(KEPT):
                files[name] = archive.extractfile(entry).read()
    if download.wait() or not all(any(n.startswith(k) for n in files) for k in KEPT):
        sys.exit("The library could not be downloaded.")
    if b"Apache License" not in files["LICENSE"]:
        sys.exit("The library's licence has changed. Read it before going on.")
    shutil.rmtree(upstream)
    for name, content in files.items():
        path = upstream / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)


def replace_catalogue(revision):
    page = json.loads(get(MODELS % ("api/models/", f"revision/{revision}?blobs=true")))
    files = {f["rfilename"]: f for f in page["siblings"]}
    path = HERE / "kalam" / "catalogue.c"
    code = path.read_text()
    code = re.sub(r"(resolve/)[0-9a-f]{40}(/models/)", rf"\g<1>{page['sha']}\g<2>", code)

    def refresh(match):
        name = match.group(1)
        entry = files[f"models/{name}.gz"]
        # The last four bytes of a gzip file are its unpacked size.
        tail = get(MODELS % ("", f"resolve/{page['sha']}/models/{name}.gz"), "-r", f"{entry['size'] - 4}-")
        size = struct.unpack("<I", tail)[0]
        return f'{{"{name}", {entry["size"]}, {size},\n      "{entry["lfs"]["sha256"]}"}}'

    code = re.sub(r'\{"([\w.-]+)", \d+, \d+,\s+"[0-9a-f]{64}"\}', refresh, code)
    path.write_text(code)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    replace_library(sys.argv[1])
    replace_catalogue(sys.argv[2])
    print("Updated. Note the new commit and revision in tinyasr/README.md.")
