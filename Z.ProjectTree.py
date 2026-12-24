#!/usr/bin/env python3
"""Generate a directory tree in ProjectTree.log respecting Git ignore/unignore rules and default heavy folders."""

from __future__ import annotations

import argparse
import subprocess
from pathlib import Path

DEFAULT_IGNORED_DIRS: set[str] = {
    "node_modules",
    "dist",
    "build",
    "out",
    "target",
    "coverage",
    ".next",
    ".nuxt",
    ".output",
    ".parcel-cache",
    ".turbo",
    ".cache",
    ".pytest_cache",
    ".mypy_cache",
    ".ruff_cache",
    "__pycache__",
    ".venv",
    "venv",
    "env",
    ".tox",
    ".idea",
    ".vscode",
}


def is_default_ignored(path: Path, root: Path, use_default_ignores: bool) -> bool:
    """Return True if the path is skipped by default when not explicitly unignored in .gitignore."""
    if path.resolve() == (root / "ProjectTree.log").resolve():
        return True
    if use_default_ignores and path.name in DEFAULT_IGNORED_DIRS:
        return True
    return False


def check_git_ignore_status(
    root: Path, candidates: list[Path]
) -> tuple[set[Path], set[Path]]:
    """Return (ignored_paths, explicitly_unignored_paths) from `git check-ignore -v`."""
    if not candidates:
        return set(), set()

    rel_paths = [p.relative_to(root).as_posix() for p in candidates]

    try:
        proc = subprocess.run(
            ["git", "-C", str(root), "check-ignore", "--no-index", "-v", "-z", "--stdin"],
            input="\0".join(rel_paths) + "\0",
            text=True,
            capture_output=True,
            check=False,
        )
    except FileNotFoundError:
        return set(), set()

    if proc.returncode not in (0, 1):
        raise RuntimeError(f"git check-ignore failed: {proc.stderr.strip()}")

    ignored: set[Path] = set()
    explicitly_unignored: set[Path] = set()

    # With `-v -z`, each record is 4 NUL-delimited fields: source, linenum, pattern, pathname
    fields = proc.stdout.split("\0")
    for i in range(0, len(fields) - 3, 4):
        _source, _linenum, pattern, pathname = fields[i : i + 4]
        if not pathname:
            continue
        resolved = (root / Path(pathname)).resolve()
        if pattern.startswith("!"):
            explicitly_unignored.add(resolved)
        else:
            ignored.add(resolved)

    return ignored, explicitly_unignored


def sort_entries(entries: list[Path]) -> list[Path]:
    """Sort directories first, then files; alphabetical (case-insensitive) within each."""
    dirs = sorted([p for p in entries if p.is_dir()], key=lambda p: p.name.lower())
    files = sorted([p for p in entries if not p.is_dir()], key=lambda p: p.name.lower())
    return dirs + files


def build_tree_lines(
    root: Path,
    current_dir: Path,
    prefix: str = "",
    use_default_ignores: bool = True,
) -> list[str]:
    """Recursively build tree lines for `current_dir`."""
    try:
        raw_children = [
            p.resolve() for p in current_dir.iterdir() if p.name != ".git"
        ]
    except PermissionError:
        return [f"{prefix}[Permission Denied]"]

    ignored, explicitly_unignored = check_git_ignore_status(root, raw_children)

    visible_children = sort_entries(
        [
            p
            for p in raw_children
            if p not in ignored
            and (
                p in explicitly_unignored
                or not is_default_ignored(p, root, use_default_ignores)
            )
        ]
    )

    lines: list[str] = []
    total = len(visible_children)

    for idx, child in enumerate(visible_children):
        is_last = idx == total - 1
        connector = "└── " if is_last else "├── "
        display_name = f"{child.name}/" if child.is_dir() else child.name
        lines.append(f"{prefix}{connector}{display_name}")

        if child.is_dir():
            extension = "    " if is_last else "│   "
            lines.extend(
                build_tree_lines(root, child, prefix + extension, use_default_ignores)
            )

    return lines


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Write a Git-aware directory tree (folders first) to ProjectTree.log."
    )
    parser.add_argument(
        "root",
        nargs="?",
        default=".",
        help="Path to the project root folder (default: current directory)",
    )
    parser.add_argument(
        "--no-default-ignores",
        action="store_true",
        help="Disable built-in default ignored folders (node_modules, dist, build, etc.)",
    )
    args = parser.parse_args()

    root = Path(args.root).resolve()
    if not root.is_dir():
        raise NotADirectoryError(f"Target is not a directory: {root}")

    output_file = root / "Z.ProjectTree.log"
    header = f"{root.name}/"
    tree_lines = build_tree_lines(
        root,
        root,
        use_default_ignores=not args.no_default_ignores,
    )
    content = "\n".join([header, *tree_lines]) + "\n"

    output_file.write_text(content, encoding="utf-8")
    print(f"Wrote tree to {output_file}")


if __name__ == "__main__":
    main()