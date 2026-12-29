"""Проверки комплекта и двух приватных выгрузок. Python 3.11+, только стандартная библиотека."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PINS = {
    "re2": ("research-re2", "e34de09004cdb4fbb52780c3842024ea65380c56"),
    "re3": ("research-re3", "3ef69208a7ec4b2e7b09281ac2ac2e108550c9ec"),
}
STATES = {"pending", "candidate", "partial", "verified", "unknown", "conflict", "design", "na"}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read_json(relative):
    return json.loads((ROOT / relative).read_text(encoding="utf-8-sig"))


def read_table(relative):
    with (ROOT / relative).open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def hashes(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def index(rows, key):
    result = {row[key]: row for row in rows}
    require(len(result) == len(rows) and all(result), f"Invalid or duplicate {key}")
    return result


def check_tables(data):
    rooms = index(read_table("work/mapping.tsv"), "atlas_id")
    links = index(read_table("work/links.tsv"), "link_id")
    evidence = index(read_table("work/evidence.tsv"), "evidence_id")
    require(set(rooms) == set(data["rooms"]), "Room keys changed")
    edges = index(data["edges"], "id")
    require(set(links) == set(edges), "Link keys changed")
    for key, entry in links.items():
        require(all(entry[c] == edges[key][c] and entry[c] in rooms for c in ("a", "b")), key)
    groups = {
        "room": (rooms, "mapping geometry cameras doors spawns conditions"),
        "link": (links, "origin_review a_to_b b_to_a"),
    }
    for proof, row in evidence.items():
        entity = row["target_type"]
        require(entity in groups and row["target_id"] in groups[entity][0], proof)
        require(row["status"] in STATES - {"pending"}, proof)
        require(row["game"] in {"RE2", "RE3", "CITY"}, proof)
        require(all(row[k] for k in ("aspect", "finding", "reasoning", "scope")), proof)
        if row["status"] == "verified":
            require(row["path"] and row["locator"], "Missing evidence locator " + proof)
            if row["game"] != "CITY":
                require(len(row["commit"]) == 40 and row["physical_id"], "Missing pin or room " + proof)
    for entity, (items, columns) in groups.items():
        for key, row in items.items():
            refs = {value.strip() for value in row["evidence_ids"].split(",") if value.strip()}
            for proof in refs:
                require(proof in evidence and evidence[proof]["target_id"] == key
                        and evidence[proof]["target_type"] == entity, f"{key} -> {proof}")
            for column in columns.split():
                state = row[column]
                require(state in STATES, f"{key} {column}: invalid status {state}")
                if state == "verified":
                    require(any(evidence[p]["aspect"] == column and evidence[p]["status"] == "verified"
                                for p in refs), f"{key} {column}: missing verified evidence")
                if state in {"na", "unknown", "conflict"}:
                    require(refs or row["notes"], f"{key} {column}: missing reason")
    pending = sum(row["mapping"] == "pending" for row in rooms.values())
    print(f"Work: {len(rooms)} rooms, {pending} pending mappings, {len(links)} links, {len(evidence)} evidence rows")


def check():
    manifest = read_json("MANIFEST.json")
    changed = []
    for path, digest in manifest["sha256"].items():
        target = ROOT / path
        require(target.is_file(), f"Missing: {path}")
        if hashes(target) != digest:
            if path.startswith("work/"):
                changed.append(path)
            else:
                raise ValueError(f"Unexpected change: {path}")
    if changed:
        print("Working files edited since delivery:", ", ".join(changed))
    html = (ROOT / "atlas/Raccoon-City.html").read_text(encoding="utf-8")
    data, _ = json.JSONDecoder().raw_decode(html.split("const DATA=", 1)[1])
    require(data == read_json("source/atlas-data.json"), "DATA mismatch")
    require((len(data["rooms"]), len(data["edges"]), len(data["floors"])) == (228, 267, 28), "Counts")
    check_tables(data)
    episodes = read_table("source/timeline.tsv")
    for branch in ("0", "1"):
        rows = [r for r in episodes if r["branch"] == branch]
        require("".join(dict.fromkeys(r["segment"] for r in rows)) == "JAaBbCcDdKF", "Timeline order")
        players = [r["actor"] for r in rows if r["actor"] not in {"J", "C", "F"}]
        require(sum(left != right for left, right in zip(players, players[1:])) == 7, "Switch count")
    re2 = read_table("source/re2-scenario-index.tsv")
    re3 = read_table("source/re3-scene-index.tsv")
    require(len(re2) == len({(row["scenario"], row["id"]) for row in re2}) == 500, "RE2 rows")
    require(len(index(re3, "id")) == 155, "RE3 rows")
    exports = {(r["repo"], r["path"]) for r in read_table("source/export-checksums.tsv")}
    require(len(exports) == 1501, "Export inventory")
    for game, items in (("re2", re2), ("re3", re3)):
        for row in items:
            for field, value in row.items():
                if field.endswith("_path") and field != "delayed_key_path":
                    require((game, value) in exports, value)
    print(f"OK: {len(manifest['sha256'])} packaged files, 2 timelines, 500 RE2 rows, 155 RE3 scenes")
    print("This checks the handoff, not in-game reachability.")


def git(*args, cwd=None):
    cmd = ["git", "-c", "core.autocrlf=false", *map(str, args)]
    result = subprocess.run(cmd, cwd=cwd, env={**os.environ, "GIT_TERMINAL_PROMPT": "0"},
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=600, check=False)
    if result.returncode:
        raise RuntimeError(f"git {args[0]} failed ({result.returncode}). Check local Git access and revision.")
    return result.stdout.decode("utf-8", errors="replace").strip()


def inspect_repo(folder, pin):
    require(folder.is_dir(), f"Missing clone {folder}")
    require(Path(git("rev-parse", "--show-toplevel", cwd=folder)).resolve() == folder.resolve(), "Use repository root")
    head = git("rev-parse", "HEAD", cwd=folder)
    tree = git("rev-parse", "HEAD^{tree}", cwd=folder)
    require(head == pin["commit"] and tree == pin["tree"], f"Different checkout, HEAD={head}. Left untouched.")
    require(not git("status", "--porcelain", "--untracked-files=normal", cwd=folder), "Dirty clone left untouched")
    try:
        tip = git("rev-parse", "--verify", "origin/main", cwd=folder)
    except RuntimeError:
        return
    if tip != head:
        print("Local origin/main differs:", tip, "(not used)")


def prepare_repo(name, pin, supplied, fetch):
    repo, commit = PINS[name]
    url = f"https://example.invalid/owner/{repo}.git"
    local_config = ROOT / "recovery/owner/repositories.json"
    if local_config.is_file():
        import re
        entry = read_json("recovery/owner/repositories.json")[name]
        require(entry["commit"] == commit and entry["tree"] == pin["tree"], "Unexpected source pin")
        require(re.fullmatch(r"https://github[.]com/[A-Za-z0-9_-]+/[A-Za-z0-9_.-]+[.]git", entry["url"]),
                "Unexpected repository URL")
        pin = entry
        url = entry["url"]
    elif fetch and supplied is None:
        raise ValueError("Restore the private owner catalog or specify local --re2/--re3 checkouts.")
    require((pin["url"], pin["commit"]) == (url, commit), f"Unexpected pin: {name}")
    dest = ROOT / ".local" / f"{name}-{commit[:10]}"
    if supplied is not None:
        dest = Path(supplied).resolve()
    elif not dest.exists() and fetch:
        dest.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=name + "-", dir=dest.parent) as tmp:
            fresh = Path(tmp) / "clone"
            git("clone", "--no-checkout", "--no-tags", "--", url, fresh)
            git("checkout", "--detach", commit, cwd=fresh)
            inspect_repo(fresh, pin)
            require(not dest.exists(), "Destination already exists")
            fresh.rename(dest)
    inspect_repo(dest, pin)
    return dest


def verify_files(name, dest):
    rows = [r for r in read_table("source/export-checksums.tsv") if r["repo"] == name]
    failures = []
    for row in rows:
        path = (dest / row["path"]).resolve()
        if (not path.is_relative_to(dest.resolve()) or not path.is_file()
                or path.stat().st_size != int(row["bytes"]) or hashes(path) != row["sha256"]):
            failures.append(row["path"])
    require(not failures, f"{len(failures)} byte mismatches, check CRLF/checkout. First: {failures[:4]}")
    print(f"OK: {name}, {len(rows)} files including manifests, byte-for-byte, {dest}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("check", "sources"), nargs="?", default="check")
    parser.add_argument("--fetch", action="store_true", help="Clone missing pinned repositories in .local")
    parser.add_argument("--re2", type=Path, help="Existing clean RE2 clone")
    parser.add_argument("--re3", type=Path, help="Existing clean RE3 clone")
    parser.add_argument("--only", choices=tuple(PINS))
    args = parser.parse_args()
    check()
    if args.action == "check":
        return 0
    failed = False
    for name, pin in read_json("source/repos.json").items():
        if args.only and args.only != name:
            continue
        try:
            folder = prepare_repo(name, pin, getattr(args, name), args.fetch)
            verify_files(name, folder)
        except (ValueError, RuntimeError, OSError, subprocess.SubprocessError) as error:
            failed = True
            print(f"UNVERIFIED {name}: {error}", file=sys.stderr)
    return 2 if failed else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, OSError, IndexError, csv.Error) as error:
        print(f"CHECK FAILED: {error}", file=sys.stderr)
        sys.exit(1)
