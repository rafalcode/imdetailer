#!/usr/bin/env python3
# imdbatch.py
# run the imdetailer programs over whole folders of images.
# The conft file next to each image decides which program is used, see README.
# Results go to a text log, one line per image.

import argparse, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

HERE = Path(__file__).resolve().parent # the programs are expected beside this script
POSTFIX = {"imdac3": "_imda.png", "imdm3": "_imdm.png", "imdmsq3": "_imdmsq.png", "inset0": "_ins0.png", "imdwiki": "_wiki.png"}
BYLINES = {2: "imdm3", 4: "inset0", 6: "imdmsq3"} # number of conft lines each program needs. imdwiki takes any number of points, so only with -p
TIMEOUT = 120 # seconds for one image

def find_images(paths):
    """Folders give all the JPEGs directly inside them (no subfolders)."""
    found = {}
    for p in map(Path, paths):
        if p.is_dir():
            imgs = sorted(f for f in p.iterdir() if f.is_file() and f.suffix.lower() in (".jpg", ".jpeg"))
        elif p.is_file():
            imgs = [p]
        else:
            sys.exit(f"No such file or folder: {p}")
        for i in imgs:
            found[i.resolve()] = None # a dict keeps the order, and drops duplicates
    return list(found)

def choose(img, forced):
    """Returns program and a note. If program is None, the note is why the image has to be skipped."""
    if forced == "imdac3":
        return "imdac3", "centre"
    conft = img.with_suffix(".conft")
    if not conft.exists():
        return (None, "no conft file") if forced else ("imdac3", "centre")
    lines = conft.read_text(errors="replace").splitlines()
    try:
        points = [float(l) for l in lines]
    except ValueError:
        return None, "conft file has lines that are not numbers"
    if forced == "imdwiki":
        if not points or len(points) % 2:
            return None, f"conft file has {len(points)} lines, needs 2 for each point"
        prog = forced
    else:
        prog = BYLINES.get(len(points))
    if prog is None or (forced and prog != forced):
        need = [str(k) for k, v in BYLINES.items() if forced in (None, v)]
        return None, f"conft file has {len(points)} lines, needs {' or '.join(need)}"
    if img.suffix != ".jpg":
        return None, f"{prog} needs the extension to be .jpg"
    return prog, "points " + " ".join(f"{p:g}" for p in points)

def up_to_date(img, prog, out):
    if not out.exists():
        return False
    newest = img.stat().st_mtime_ns
    if prog != "imdac3":
        newest = max(newest, img.with_suffix(".conft").stat().st_mtime_ns)
    return out.stat().st_mtime_ns >= newest

def mtime(f):
    return f.stat().st_mtime_ns if f.exists() else None

def process(img, args):
    """Returns status, program, output and note."""
    prog, note = choose(img, args.program)
    if prog is None:
        return "SKIPPED", "-", "-", note
    out = img.with_name(img.stem + POSTFIX[prog])
    if not args.force and up_to_date(img, prog, out):
        return "UPTODATE", prog, out, note
    if args.dry_run:
        return "WOULDRUN", prog, out, note

    before = mtime(out)
    # imdac3 wants the whole filename, the others only the root of it.
    arg = img.name if prog == "imdac3" else img.stem
    try:
        r = subprocess.run([HERE / prog, arg], cwd=img.parent, stdin=subprocess.DEVNULL,
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace", timeout=TIMEOUT)
        if r.returncode == 0 and mtime(out) not in (None, before):
            return "OK", prog, out, note
        err = r.stderr.strip().splitlines()
        why = err[-1] if err else f"exit code {r.returncode}"
    except subprocess.TimeoutExpired:
        why = f"took more than {TIMEOUT}s"
    except OSError as e:
        why = str(e)
    if mtime(out) != before: # half written: remove, or the next run would think it's up to date.
        out.unlink(missing_ok=True)
    return "FAILED", prog, out, why

def main():
    ap = argparse.ArgumentParser(description="Run imdetailer over many images. The conft file of each image decides the program.")
    ap.add_argument("paths", nargs="+", help="folders and/or JPEG images")
    ap.add_argument("-p", "--program", choices=list(POSTFIX), help="use only this program")
    ap.add_argument("-f", "--force", action="store_true", help="redo images whose output is up to date")
    ap.add_argument("-n", "--dry-run", action="store_true", help="only show what would be done")
    ap.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 1, help="how many at the same time (default: %(default)s)")
    ap.add_argument("-l", "--log", default="imdbatch.log", help="log file, gets appended to (default: %(default)s)")
    args = ap.parse_args()
    if args.jobs < 1:
        ap.error("--jobs must be at least 1")

    missing = [p for p in ([args.program] if args.program else POSTFIX) if not (HERE / p).exists()]
    if missing and not args.dry_run:
        sys.exit(f"Not built yet: {', '.join(missing)}. Run make in {HERE} first.")
    images = find_images(args.paths)
    if not images:
        sys.exit("No JPEG images found.")

    counts = {}
    log = open(os.devnull if args.dry_run else args.log, "a", errors="surrogateescape")
    with log, ThreadPoolExecutor(args.jobs) as pool:
        jobs = {pool.submit(process, i, args): i for i in images}
        try:
            for n, job in enumerate(as_completed(jobs), 1):
                img = jobs[job]
                try:
                    status, prog, out, note = job.result()
                except OSError as e: # unreadable conft, image gone meanwhile ...
                    status, prog, out, note = "FAILED", "-", "-", str(e)
                counts[status] = counts.get(status, 0) + 1
                print(time.strftime("%Y-%m-%d %H:%M:%S"), status, prog, img, out, note, sep="\t", file=log, flush=True)
                shown = os.fsencode(img.name).decode(errors="replace")
                print(f"[{n}/{len(images)}] {status} {prog} {shown}: {note}")
        except KeyboardInterrupt:
            pool.shutdown(cancel_futures=True)
            sys.exit("Stopped. Run it again to carry on.")

    print(", ".join(f"{v} {k}" for k, v in sorted(counts.items())) + ("" if args.dry_run else f". Log: {args.log}"))
    sys.exit(1 if counts.get("FAILED") else 0)

if __name__ == "__main__":
    main()
