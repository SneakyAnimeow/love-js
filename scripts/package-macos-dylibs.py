#!/usr/bin/env python3
# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)
"""Bundle non-system macOS dylibs next to liblove_node.node.

Usage:
    python3 scripts/package-macos-dylibs.py <path/to/staged/build/liblove_node.node>

The addon and every copied dylib have their Mach-O references rewritten so
they load each other via @loader_path, then all of them are re-signed ad-hoc.
"""

from __future__ import annotations

import glob
import os
import shutil
import subprocess
import sys

SYSTEM_PREFIXES = ("/usr/lib/", "/System/Library/")
HOMEBREW_FALLBACK_PATTERNS = (
    "/opt/homebrew/lib",
    "/opt/homebrew/opt/*/lib",
    "/usr/local/lib",
    "/usr/local/opt/*/lib",
)


def run(cmd: list[str], *, capture: bool = False) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        cmd,
        check=True,
        text=True,
        capture_output=capture,
    )


def is_system_path(path: str) -> bool:
    return path.startswith(SYSTEM_PREFIXES)


def fallback_dirs() -> list[str]:
    env_dirs = os.environ.get("LOVE_JS_DYLIB_SEARCH_DIRS", "").strip()
    if env_dirs:
        dirs: list[str] = []
        for pattern in env_dirs.split(os.pathsep):
            pattern = pattern.strip()
            if not pattern:
                continue
            if "*" in pattern:
                dirs.extend(sorted(glob.glob(pattern)))
            else:
                dirs.append(pattern)
        return [d for d in dirs if os.path.isdir(d)]

    dirs = []
    for pattern in HOMEBREW_FALLBACK_PATTERNS:
        if "*" in pattern:
            dirs.extend(sorted(glob.glob(pattern)))
        else:
            dirs.append(pattern)
    return [d for d in dirs if os.path.isdir(d)]


def macho_dependencies(binary: str) -> list[str]:
    """Return the install names from 'otool -L' (excluding system libraries)."""
    result = run(["otool", "-L", binary], capture=True)
    deps: list[str] = []
    for line in result.stdout.splitlines()[1:]:
        if "(compatibility version" not in line:
            continue
        dep = line.split("(compatibility version", 1)[0].strip()
        if dep and not is_system_path(dep):
            deps.append(dep)
    return deps


def lc_rpaths(binary: str) -> list[str]:
    result = run(["otool", "-l", binary], capture=True)
    lines = result.stdout.splitlines()
    rpaths: list[str] = []
    for i, line in enumerate(lines):
        if line.strip() != "cmd LC_RPATH":
            continue
        for j in range(i + 1, min(i + 10, len(lines))):
            stripped = lines[j].strip()
            if not stripped.startswith("path "):
                continue
            path = stripped[len("path ") :]
            if " (offset " in path:
                path = path.rsplit(" (offset ", 1)[0]
            if path:
                rpaths.append(path)
            break
    return rpaths


def first_existing(candidates: list[str]) -> str | None:
    for candidate in candidates:
        if candidate and os.path.exists(candidate):
            return os.path.realpath(candidate)
    return None


def resolve_dependency(dep: str, binary: str, main_binary: str) -> str:
    """Resolve a non-system dependency to a real file on disk."""
    binary_dir = os.path.dirname(os.path.abspath(binary))
    main_dir = os.path.dirname(os.path.abspath(main_binary))
    fallbacks = fallback_dirs()
    basename = os.path.basename(dep)
    resolved: str | None = None

    if dep.startswith("@rpath/"):
        rest = dep[len("@rpath/") :]
        candidates: list[str] = []
        for rpath in lc_rpaths(binary):
            expanded = rpath.replace("@loader_path", binary_dir).replace(
                "@executable_path", main_dir
            )
            candidates.append(os.path.join(expanded, rest))
        candidates.append(os.path.join(main_dir, "libs", rest))
        for directory in fallbacks:
            candidates.append(os.path.join(directory, rest))
            candidates.append(os.path.join(directory, basename))
        resolved = first_existing(candidates)
    elif dep.startswith("@loader_path/"):
        rest = dep[len("@loader_path/") :]
        candidates = [
            os.path.join(binary_dir, rest),
            os.path.join(main_dir, rest),
            os.path.join(main_dir, "libs", rest),
        ]
        candidates.extend(os.path.join(d, rest) for d in fallbacks)
        candidates.extend(os.path.join(d, basename) for d in fallbacks)
        resolved = first_existing(candidates)
    elif dep.startswith("@executable_path/"):
        rest = dep[len("@executable_path/") :]
        candidates = [
            os.path.join(main_dir, rest),
            os.path.join(main_dir, "libs", rest),
            os.path.join(binary_dir, rest),
        ]
        candidates.extend(os.path.join(d, basename) for d in fallbacks)
        resolved = first_existing(candidates)
    elif os.path.isabs(dep):
        if os.path.exists(dep):
            resolved = os.path.realpath(dep)
        else:
            candidates = [os.path.join(d, basename) for d in fallbacks]
            resolved = first_existing(candidates)
    else:
        candidates = [
            os.path.join(binary_dir, dep),
            os.path.join(main_dir, dep),
        ]
        candidates.extend(os.path.join(d, basename) for d in fallbacks)
        resolved = first_existing(candidates)

    if not resolved:
        raise RuntimeError(f"Could not resolve dependency {dep!r} of {binary}")
    return resolved


def main() -> int:
    if len(sys.argv) != 2:
        print(
            "Usage: python3 scripts/package-macos-dylibs.py <path/to/build/liblove_node.node>",
            file=sys.stderr,
        )
        return 2

    node = os.path.abspath(sys.argv[1])
    if not os.path.isfile(node):
        print(f"Error: addon not found at {node}", file=sys.stderr)
        return 1

    libs_dir = os.path.join(os.path.dirname(node), "libs")
    os.makedirs(libs_dir, exist_ok=True)

    # realpath of source dylib -> basename in libs/
    packaged_by_source: dict[str, str] = {}
    # basename in libs/ -> realpath of source dylib (collision check)
    source_by_basename: dict[str, str] = {}
    # original binary path -> list of (old dependency string, target basename)
    edges: dict[str, list[tuple[str, str]]] = {}
    queue: list[str] = [node]
    visited: set[str] = set()

    while queue:
        binary = queue.pop(0)
        if binary in visited:
            continue
        visited.add(binary)
        edges[binary] = []
        for dep in macho_dependencies(binary):
            resolved = resolve_dependency(dep, binary, node)
            basename = os.path.basename(resolved)
            existing_source = source_by_basename.get(basename)
            if existing_source and existing_source != resolved:
                raise RuntimeError(
                    f"Conflicting dylibs named {basename}: {existing_source} and {resolved}"
                )
            if resolved not in packaged_by_source:
                packaged_by_source[resolved] = basename
                source_by_basename[basename] = resolved
                dest = os.path.join(libs_dir, basename)
                if os.path.realpath(dest) != resolved:
                    shutil.copyfile(resolved, dest)
                os.chmod(dest, 0o644)
                queue.append(resolved)
            edges[binary].append((dep, basename))

    # sdl2-compat dynamically dlopens @loader_path/libSDL3.dylib at runtime (not listed in otool -L).
    if any(name.startswith("libSDL2") for name in source_by_basename):
        sdl3_candidates = [
            os.path.join(d, fname)
            for d in fallback_dirs()
            for fname in ("libSDL3.0.dylib", "libSDL3.dylib")
        ]
        sdl3_real = first_existing(sdl3_candidates)
        if sdl3_real and sdl3_real not in packaged_by_source:
            sdl3_base = "libSDL3.dylib"
            packaged_by_source[sdl3_real] = sdl3_base
            source_by_basename[sdl3_base] = sdl3_real
            dest = os.path.join(libs_dir, sdl3_base)
            if os.path.realpath(dest) != sdl3_real:
                shutil.copyfile(sdl3_real, dest)
            os.chmod(dest, 0o644)
            edges[sdl3_real] = []
            for dep in macho_dependencies(sdl3_real):
                resolved = resolve_dependency(dep, sdl3_real, node)
                basename = os.path.basename(resolved)
                if resolved not in packaged_by_source:
                    packaged_by_source[resolved] = basename
                    source_by_basename[basename] = resolved
                    d2 = os.path.join(libs_dir, basename)
                    if os.path.realpath(d2) != resolved:
                        shutil.copyfile(resolved, d2)
                    os.chmod(d2, 0o644)
                edges[sdl3_real].append((dep, basename))
            link_path = os.path.join(libs_dir, "libSDL3.0.dylib")
            if os.path.lexists(link_path):
                os.unlink(link_path)
            os.symlink("libSDL3.dylib", link_path)

    # Rewrite the addon's references to point into its sibling libs/ directory.
    for old_dep, target_basename in edges.get(node, []):
        new_dep = f"@loader_path/libs/{target_basename}"
        if old_dep != new_dep:
            run(["install_name_tool", "-change", old_dep, new_dep, node])

    # Rewrite each copied dylib's install ID and inter-dylib references.
    for source, basename in packaged_by_source.items():
        dest = os.path.join(libs_dir, basename)
        run(["install_name_tool", "-id", f"@loader_path/{basename}", dest])
        for old_dep, target_basename in edges.get(source, []):
            new_dep = f"@loader_path/{target_basename}"
            if old_dep != new_dep:
                run(["install_name_tool", "-change", old_dep, new_dep, dest])
        os.chmod(dest, 0o644)

    # Ad-hoc sign the addon and every bundled dylib after all Mach-O edits.
    run(["codesign", "--force", "--sign", "-", node])
    for basename in sorted(packaged_by_source.values()):
        dest = os.path.join(libs_dir, basename)
        os.chmod(dest, 0o644)
        run(["codesign", "--force", "--sign", "-", dest])

    print(
        f"Packaged {len(packaged_by_source)} dylib(s) into {libs_dir} "
        f"and ad-hoc signed {os.path.basename(node)}."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
