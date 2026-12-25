#!/usr/bin/env python3
# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)
"""Fetch and assemble an isolated macOS arm64 Homebrew sysroot for cross-compiling
love-js on an x86_64 macOS runner (e.g. macos-15-intel).

Usage:
    python3 scripts/setup-macos-arm64-sysroot.py <output_sysroot_dir> [bottle_tag]

Default bottle_tag: arm64_sequoia
"""

from __future__ import annotations

import glob
import json
import os
import shutil
import stat
import subprocess
import sys
import tarfile

ROOT_FORMULAE = [
    "sdl2",
    "freetype",
    "openal-soft",
    "libogg",
    "libvorbis",
    "theora",
    "libmodplug",
    "mpg123",
]


def run(cmd: list[str], *, capture: bool = False) -> subprocess.CompletedProcess[str]:
    return subprocess.run(cmd, check=True, text=True, capture_output=capture)


def list_formulae() -> tuple[list[str], dict[str, str]]:
    """Resolve canonical formula names and all transitive runtime dependencies via brew info --json=v2."""
    queue = list(ROOT_FORMULAE)
    visited: set[str] = set()
    ordered: list[str] = []
    aliases: dict[str, str] = {}

    while queue:
        batch = []
        while queue:
            name = queue.pop(0)
            if name not in visited:
                visited.add(name)
                batch.append(name)
        if not batch:
            break

        res = run(["brew", "info", "--json=v2", *batch], capture=True)
        info = json.loads(res.stdout)
        for idx, item in enumerate(info.get("formulae", [])):
            canonical = item["name"]
            if idx < len(batch) and batch[idx] != canonical:
                aliases[batch[idx]] = canonical
            if canonical not in ordered:
                ordered.append(canonical)
            visited.add(canonical)
            for dep in item.get("dependencies", []):
                if dep not in visited:
                    queue.append(dep)

    return ordered, aliases


def patch_text_file(path: str, sysroot: str, cellar: str) -> None:
    try:
        raw = open(path, "rb").read()
    except OSError:
        return
    if b"@@HOMEBREW_" not in raw:
        return
    updated = (
        raw.replace(b"@@HOMEBREW_PREFIX@@", sysroot.encode("utf-8"))
        .replace(b"@@HOMEBREW_CELLAR@@", cellar.encode("utf-8"))
    )
    os.chmod(path, os.stat(path).st_mode | stat.S_IWUSR)
    with open(path, "wb") as fh:
        fh.write(updated)


def patch_dylib_placeholders(dylib_path: str, sysroot: str, cellar: str) -> None:
    if os.path.islink(dylib_path):
        return
    res = run(["otool", "-L", dylib_path], capture=True)
    lines = res.stdout.splitlines()
    if len(lines) < 2:
        return

    os.chmod(dylib_path, os.stat(dylib_path).st_mode | stat.S_IWUSR)

    def replace_placeholders(p: str) -> str:
        return p.replace("@@HOMEBREW_PREFIX@@", sysroot).replace("@@HOMEBREW_CELLAR@@", cellar)

    # First entry after header is the library's own install name (LC_ID_DYLIB)
    own_id = lines[1].split("(compatibility version", 1)[0].strip()
    if "@@HOMEBREW_" in own_id:
        run(["install_name_tool", "-id", replace_placeholders(own_id), dylib_path])

    for line in lines[2:]:
        if "(compatibility version" not in line:
            continue
        dep = line.split("(compatibility version", 1)[0].strip()
        if "@@HOMEBREW_" in dep:
            run(["install_name_tool", "-change", dep, replace_placeholders(dep), dylib_path])

    # Also patch LC_RPATH entries containing @@HOMEBREW_*@@
    rpath_res = run(["otool", "-l", dylib_path], capture=True)
    rlines = rpath_res.stdout.splitlines()
    for i, line in enumerate(rlines):
        if line.strip() != "cmd LC_RPATH":
            continue
        for j in range(i + 1, min(i + 10, len(rlines))):
            s = rlines[j].strip()
            if not s.startswith("path "):
                continue
            rp = s[len("path ") :]
            if " (offset " in rp:
                rp = rp.rsplit(" (offset ", 1)[0]
            if "@@HOMEBREW_" in rp:
                run(["install_name_tool", "-rpath", rp, replace_placeholders(rp), dylib_path])
            break


def merge_tree(src_dir: str, dst_dir: str) -> None:
    if not os.path.isdir(src_dir):
        return
    os.makedirs(dst_dir, exist_ok=True)
    for root, dirs, files in os.walk(src_dir):
        rel = os.path.relpath(root, src_dir)
        target_root = dst_dir if rel == "." else os.path.join(dst_dir, rel)
        os.makedirs(target_root, exist_ok=True)
        for d in dirs:
            src_sub = os.path.join(root, d)
            dst_sub = os.path.join(target_root, d)
            if os.path.islink(src_sub):
                if os.path.lexists(dst_sub):
                    os.unlink(dst_sub)
                os.symlink(os.readlink(src_sub), dst_sub)
        for fname in files:
            src_file = os.path.join(root, fname)
            dst_file = os.path.join(target_root, fname)
            if os.path.lexists(dst_file):
                os.unlink(dst_file)
            if os.path.islink(src_file):
                os.symlink(os.readlink(src_file), dst_file)
            else:
                shutil.copy2(src_file, dst_file)


def main() -> int:
    if len(sys.argv) < 2 or len(sys.argv) > 3:
        print(f"Usage: {sys.argv[0]} <output_sysroot_dir> [bottle_tag]", file=sys.stderr)
        return 1

    sysroot = os.path.abspath(sys.argv[1])
    bottle_tag = sys.argv[2] if len(sys.argv) == 3 else "arm64_sequoia"
    cellar = os.path.join(sysroot, "Cellar")
    opt_dir = os.path.join(sysroot, "opt")

    if os.path.exists(sysroot):
        shutil.rmtree(sysroot)
    os.makedirs(cellar, exist_ok=True)
    os.makedirs(opt_dir, exist_ok=True)

    formulae, aliases = list_formulae()
    print(f"Fetching {len(formulae)} Homebrew bottles for {bottle_tag}: {', '.join(formulae)}")
    run(["brew", "fetch", f"--bottle-tag={bottle_tag}", *formulae])

    extracted_dirs: dict[str, str] = {}
    for formula in formulae:
        cache_path = run(
            ["brew", "--cache", f"--bottle-tag={bottle_tag}", formula],
            capture=True,
        ).stdout.strip()
        if not cache_path or not os.path.isfile(cache_path):
            raise RuntimeError(f"Cached bottle not found for {formula} ({bottle_tag}): {cache_path}")
        print(f"Extracting {formula} <- {os.path.basename(cache_path)}")
        with tarfile.open(cache_path, "r:*") as tf:
            members = tf.getnames()
            if not members:
                raise RuntimeError(f"Empty bottle archive for {formula}: {cache_path}")
            top_name = members[0].split("/", 1)[0]
            tf.extractall(cellar)

        versions = sorted(glob.glob(os.path.join(cellar, top_name, "*")))
        if not versions:
            raise RuntimeError(f"No extracted version directory for {top_name} in {cellar}")
        ver_dir = versions[-1]
        extracted_dirs[formula] = ver_dir
        opt_link = os.path.join(opt_dir, top_name)
        if os.path.lexists(opt_link):
            os.unlink(opt_link)
        os.symlink(ver_dir, opt_link)

        # Patch placeholders in Cellar first, then merge include/ and lib/ into top-level sysroot
        for root, _, files in os.walk(ver_dir):
            for fname in files:
                fpath = os.path.join(root, fname)
                if fname.endswith((".cmake", ".pc", ".h", ".hpp")):
                    patch_text_file(fpath, sysroot, cellar)
                elif fname.endswith(".dylib") and not os.path.islink(fpath):
                    patch_dylib_placeholders(fpath, sysroot, cellar)

        merge_tree(os.path.join(ver_dir, "include"), os.path.join(sysroot, "include"))
        merge_tree(os.path.join(ver_dir, "lib"), os.path.join(sysroot, "lib"))

    for alias, canonical in aliases.items():
        if canonical in extracted_dirs:
            alias_link = os.path.join(opt_dir, alias)
            if os.path.lexists(alias_link):
                os.unlink(alias_link)
            os.symlink(extracted_dirs[canonical], alias_link)

    # Verify key dylibs exist and match the target architecture
    expected_arch = "arm64" if bottle_tag.startswith("arm64_") else "x86_64"
    key_dylibs = [
        os.path.join(sysroot, "lib", "libSDL2.dylib"),
        os.path.join(sysroot, "lib", "libopenal.dylib"),
        os.path.join(sysroot, "lib", "libfreetype.dylib"),
    ]
    for d in key_dylibs:
        if not os.path.exists(d):
            raise RuntimeError(f"Expected {expected_arch} library missing in sysroot: {d}")
        archs = run(["lipo", "-archs", os.path.realpath(d)], capture=True).stdout.strip().split()
        if expected_arch not in archs:
            raise RuntimeError(f"Library {d} is not {expected_arch} (got: {archs})")

    print(f"macOS {expected_arch} sysroot ready at {sysroot}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
