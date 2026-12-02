#!/usr/bin/env python3
"""save-pdf: write the canvases of an online analyzer into one PDF.

    save-pdf 8889                      all canvases of http://localhost:8889
    save-pdf 8888 -o run0123.pdf       choose the output file
    save-pdf 8889 --only Detector      only canvases whose path contains "Detector"
    save-pdf http://testpc:8889        another host

The canvases are read from the analyzer's web server (THttpServer) as JSON,
the same way the browser reads them, and drawn into the PDF by ROOT
(canvases2pdf.C, called through the "root" command), one canvas per page.
The analyzer keeps running; it only answers one request per canvas.

Needs python3 and ROOT ("root" in PATH, or --root /path/to/root).
"""

import argparse
import datetime
import json
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.parse
import urllib.request

MACRO_NAME = "canvases2pdf.C"


def base_url(target):
    if target.isdigit():
        return "http://localhost:" + target
    if "://" not in target:
        target = "http://" + target
    return target.rstrip("/")


def get(url, timeout):
    with urllib.request.urlopen(url, timeout=timeout) as r:
        return r.read()


def item_url(base, path, name):
    quoted = "/".join(urllib.parse.quote(p, safe="") for p in path)
    return base + "/" + quoted + "/" + name


def find_canvases(base, timeout):
    """Paths (lists of names) of every canvas in the server's hierarchy, in its order."""
    top = json.loads(get(base + "/h.json", timeout))
    found = []

    def walk(node, path):
        kind = node.get("_kind", "")
        if kind == "ROOT.TCanvas":
            found.append(path)
            return  # the pads and histograms inside are not separate pages
        children = node.get("_childs")
        if children is None and node.get("_more") and kind in ("", "ROOT.TFolder", "Folder"):
            try:
                children = json.loads(get(item_url(base, path, "h.json"), timeout)).get("_childs")
            except Exception:
                children = None
        for child in children or []:
            name = child.get("_name")
            if name:
                walk(child, path + [name])

    for child in top.get("_childs", []):
        name = child.get("_name")
        if name:
            walk(child, [name])

    # ROOT also lists every canvas once more in a top-level "Canvases" folder of
    # its own: keep one page per canvas name, the one in the analyzer's folders.
    by_name = {}
    for path in found:
        name = path[-1]
        if name not in by_name or (by_name[name][0] == "Canvases" and len(by_name[name]) == 2):
            by_name[name] = path
    keep = set(id(p) for p in by_name.values())
    return [p for p in found if id(p) in keep]


def find_macro():
    """canvases2pdf.C, installed next to this script."""
    path = os.path.join(os.path.dirname(os.path.realpath(__file__)), MACRO_NAME)
    return path if os.path.isfile(path) else None


def main():
    ap = argparse.ArgumentParser(description="Write the canvases of an online analyzer into one PDF.")
    ap.add_argument("target", help="port (8888, 8889) or URL of the analyzer's web server")
    ap.add_argument("-o", "--output", help="PDF file (default: canvases_<port>_<date>_<time>.pdf)")
    ap.add_argument("--only", action="append", default=[],
                    help="keep only canvases whose path contains this text (can be given several times)")
    ap.add_argument("--root", default="root", help="ROOT command (default: root)")
    ap.add_argument("--timeout", type=float, default=30.0, help="seconds to wait for each request")
    args = ap.parse_args()

    base = base_url(args.target)
    port = urllib.parse.urlparse(base).port or 80
    output = args.output or datetime.datetime.now().strftime("canvases_%d_%%Y%%m%%d_%%H%%M%%S.pdf" % port)
    output = os.path.abspath(output)

    root_cmd = shutil.which(args.root)
    if not root_cmd:
        sys.exit("ROOT command '%s' not found: set up ROOT (thisroot.sh) or give --root" % args.root)
    macro = find_macro()
    if not macro:
        sys.exit("%s not found next to this script" % MACRO_NAME)

    try:
        paths = find_canvases(base, args.timeout)
    except Exception as e:
        sys.exit("cannot read %s/h.json: %s" % (base, e))
    if args.only:
        paths = [p for p in paths if any(s in "/".join(p) for s in args.only)]
    if not paths:
        sys.exit("no canvas found on %s" % base)
    print("%d canvases on %s" % (len(paths), base))

    with tempfile.TemporaryDirectory(prefix="save-pdf-") as tmp:
        lines = []
        for i, path in enumerate(paths):
            title = "/".join(path)
            try:
                data = get(item_url(base, path, "root.json"), args.timeout)
            except Exception as e:
                print("  skipped %s: %s" % (title, e))
                continue
            fname = os.path.join(tmp, "c%04d.json" % i)
            with open(fname, "wb") as f:
                f.write(data)
            lines.append(fname + "\t" + title)
        list_file = os.path.join(tmp, "list.txt")
        with open(list_file, "w") as f:
            f.write("\n".join(lines) + "\n")
        call = '%s("%s", "%s")' % (macro, list_file, output)
        r = subprocess.run([root_cmd, "-l", "-b", "-q", call], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           universal_newlines=True)
        for line in r.stdout.splitlines():
            if "canvases written" in line or "skipped" in line or "Error" in line:
                print("  " + line.strip())
        if r.returncode != 0 or not os.path.isfile(output):
            print(r.stdout)
            sys.exit("ROOT failed to write %s" % output)
    print("written: %s" % output)


if __name__ == "__main__":
    main()
