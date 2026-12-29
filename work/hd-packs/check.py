"""Read-only checks for the city's HD layout. No assets, plugins or game code are loaded."""
import argparse
import csv
import hashlib
import json
import re
import stat
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
MAIN = {
    "RE2/TeamX/20220716": "teamx-re2",
    "RE2/SHDP/2.0-hotfix": "shdp-re2",
    "RE3/TeamX/20220716": "teamx-re3",
    "RE3/SHDP/2.0": "shdp-re3",
}
ADDONS = {"RE2/RE-Enhance/3.0": "RE2", "RE3/RE-Enhance/2.2": "RE3"}
B34 = {"authority": "owner", "donor": "RE2", "physical": "10C"}
HD_DEFAULTS = {"enabled": True, "selection": "selected-game-profile", "profileSource": "donor",
               "fallback": "base-for-view", "keepEnabledOnFallback": True}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def data(name):
    return json.loads((HERE / name).read_text(encoding="utf-8-sig"))


def read_rooms():
    with (HERE.parent / "donors/registry.tsv").open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def check_profiles(config, survey):
    require(config["schemaVersion"] == 2 and config["priority"] == "P0", "version / priority")
    require(config["distribution"] == "pc-sourcenext", "distribution")
    hd = config["roomDefaults"]["hd"]
    require(hd == HD_DEFAULTS and hd["enabled"] is True and hd["keepEnabledOnFallback"] is True,
            "all rooms: HD on by default, use donor, keep HD on fallback")
    for key, decision in config["roomDecisions"].items():
        require(not {"hd", "hd_profile", "hd_enabled_by_default"}.intersection(decision),
                f"{key}: local HD override")
    require(config["roomDecisions"]["B34"] == B34, "B34: owner decision RE2 10C")
    profiles = config["profiles"]
    require(set(profiles) == set(MAIN) | set(ADDONS), "release list")
    for key, p in profiles.items():
        game, package, _ = key.split("/")
        require(p["game"] == game and p["root"] == f"Packs/{key}/", f"{key}: root")
        if key in MAIN:
            source = MAIN[key]
            require(p["kind"] == "main" and p["source"] == source, f"{key}: main")
            observed = survey["archives"][source]
        else:
            require(p["kind"] == "addon" and p["source"] == f"control/{game}/addon", f"{key}: addon")
            observed = survey["control"][game]["addon"]
        parent = {"SHDP": f"{game}/TeamX/20220716",
                  "RE-Enhance": "RE2/SHDP/2.0-hotfix" if game == "RE2" else "RE3/SHDP/2.0"}.get(package)
        require(p.get("upstream") == parent, f"{key}: upstream")
        masks = ["hires/mask"] if game == "RE2" else ["hires/mask0", "hires/mask1"]
        skins = ["hires/skin", "hires/skin2" if game == "RE2" else "hires/skin0"]
        require(p["masks"] == masks and p["skins"] == skins, f"{key}: mask/skin")
        require(p["webpByFolder"] == observed["webpByFolder"], f"{key}: folders")
        require(set(masks + skins + ["hires/bgd"]) <= p["webpByFolder"].keys(), f"{key}: roles")
        require(p["jpgExtras"] == observed.get("jpgExtras", []), f"{key}: JPG")
        cache = p["optionalCache"]
        require(cache["count"] == observed.get("cacheStats", {}).get("rooms", 0), f"{key}: cache")
        require(re.fullmatch("[0-9a-f]{64}", p["graphicsPathsSHA256"]), f"{key}: path digest")
        if cache["count"]:
            require(re.fullmatch("[0-9a-f]{64}", cache["pathsSHA256"]), f"{key}: cache digest")
    return profiles


def check_rooms(rows, example):
    rooms = {r["atlas_id"]: r for r in rows}
    require(len(rooms) == len(rows) == 228, "228 unique rooms required")
    for key, r in rooms.items():
        require(r["donor"] in ("RE2", "RE3") and r["hd_profile"] == r["donor"], f"{key}: donor/HD")
        require(r.get("hd_enabled_by_default") == "true", f"{key}: HD must default to on")
    require(all(rooms["B34"][k] == B34[k] for k in ("donor", "physical")),
            "B34: owner decision RE2 10C")
    require("решение владельца" in rooms["B34"]["reason"].lower(), "B34: decision source")
    require(example["distribution"] == "pc-sourcenext" and example["profiles"] == "profiles.json",
            "example profiles")
    require(example["room"] == "B34" and example["hd"] == HD_DEFAULTS
            and example["hd"]["enabled"] is True and example["hd"]["keepEnabledOnFallback"] is True,
            "B34: keep HD enabled")
    views = {v["id"]: v for v in example["views"]}
    require(len(views) == len(example["views"]) == 3, "B34: example views")
    gallery = ["B34/gallery/07", "B34/gallery/08"]
    for cut, name in enumerate(gallery, 7):
        v = views[name]
        src = v["source"]
        require((src["game"], src["room"], src["cut"]) == ("RE2", "10C", cut), f"{name}: donor")
        require(v["fallback"] == "base" and v["state"] and src["edition"], f"{name}: base")
        require(v["authoringPrefix"] == f"ROOM_10C_{cut:02d}", f"{name}: source label")
        candidates = v["candidates"]
        require(len(candidates) == 2 and {c["profile"] for c in candidates} ==
                {k for k in MAIN if k.startswith("RE2/")}, f"{name}: only RE2")
        require(all(c["status"] == "unverified" and c["bindings"] == [] for c in candidates),
                f"{name}: example is not evidence")
    derived = views["B34/aisle"]
    require(derived["derivedFrom"] == gallery and derived["fallback"] == "base"
            and not derived["candidates"], "B34: derived view")


def digest(paths):
    return hashlib.sha256("".join(p + "\n" for p in sorted(paths)).encode("utf-8")).hexdigest()


def check_files(profile, paths):
    """Compare exact names, even on a case-insensitive Windows file system."""
    pictures, cache, seen = [], [], set()
    for path in paths:
        parts = path.split("/")
        require(not any(x in ("", ".", "..") or x.endswith((" ", ".")) for x in parts)
                and "\\" not in path and ":" not in path, f"invalid relative path: {path}")
        folded = path.casefold()
        require(folded not in seen, f"duplicate path: {path}")
        seen.add(folded)
        if folded.endswith((".webp", ".jpg", ".jpeg")):
            pictures.append(path)
        elif folded.startswith("hires/cache/") and folded.endswith(".dat"):
            cache.append(path)
    folders = Counter(p.rpartition("/")[0] for p in pictures if p.endswith(".webp"))
    expected = profile["webpByFolder"]
    different = [f"{k} {folders[k]}/{expected.get(k, 0)}" for k in sorted(folders.keys() | expected.keys())
                 if folders[k] != expected.get(k, 0)]
    require(not different, profile["root"] + " WebP: " + ", ".join(different))
    require(sorted(p for p in pictures if p.endswith(".JPG")) == sorted(profile["jpgExtras"]),
            profile["root"] + " DATA_A/BSS JPG")
    require(digest(pictures) == profile["graphicsPathsSHA256"],
            profile["root"] + " check graphics filenames, suffixes and case")
    if cache:
        require(digest(cache) == profile["optionalCache"]["pathsSHA256"],
                profile["root"] + " cache paths changed")
    return len(pictures), len(cache)


def ordinary(path):
    info = path.lstat()
    require(not stat.S_ISLNK(info.st_mode) and not
            (getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT),
            f"link or junction: {path}")
    require(stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode), f"unexpected entry: {path}")
    return stat.S_ISDIR(info.st_mode)


def file_names(root, folder):
    for item in folder.iterdir():
        if ordinary(item):
            yield from file_names(root, item)
        else:
            yield item.relative_to(root).as_posix()


def installed(packs, profiles):
    require(packs.name == "Packs" and ordinary(packs), f"expected Packs directory: {packs}")
    results = {}
    def walk(folder):
        for item in folder.iterdir():
            if not ordinary(item) and item.name.casefold() in {"desktop.ini", "thumbs.db", ".ds_store"}:
                continue
            key = item.relative_to(packs).as_posix()
            require(item.is_dir(), f"file outside release: {key}")
            if key in profiles:
                results[key] = check_files(profiles[key], file_names(item, item))
            else:
                require(any(p.startswith(key + "/") for p in profiles), f"unknown release path: {key}")
                walk(item)
    walk(packs)
    require(results, "no releases found under Packs")
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--packs", type=Path, help="directory named Packs with unpacked profiles")
    args = parser.parse_args()
    profiles = check_profiles(data("profiles.json"), data("survey.json"))
    rooms = read_rooms()
    check_rooms(rooms, data("manifest.example.json"))
    counts = Counter(r["hd_profile"] for r in rooms)
    print(f"OK P0: HD on by default for {len(rooms)}/228, profile = donor "
          f"(RE2 {counts['RE2']}, RE3 {counts['RE3']}), B34 = RE2 10C, 4 releases + 2 addons")
    packs = args.packs or PROJECT / "Packs"
    if args.packs is None:
        matches = [p for p in PROJECT.iterdir() if p.name.casefold() == "packs"]
        if not matches:
            print("SKIP installed files: no local Packs directory")
            return
        require(matches == [packs] and matches[0].name == "Packs", "use exact root name Packs")
    for key, (pictures, cache) in installed(packs, profiles).items():
        print(f"OK paths {key}: {pictures} graphics, {cache} cache entries")
    print("Names only. Image data, camera bindings and rendering are untested.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise SystemExit(f"FAIL P0: {error}") from error
