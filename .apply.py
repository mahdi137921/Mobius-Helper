import difflib
import pathlib
import re
import sys

OP = re.compile(
    r"^\[(New|Delete|Rename|Move|Duplicate|Edit)\](?:\[(AddAt|ReplaceWith|DeleteFrom)\])?\[`([^`]+)`\](.*)$"
)
FENCE = re.compile(r"^(`{3,})([^\r\n`]*)$")
TICK_STR = r"`([^`]*)`"


def read_fence(lines: list[str], i: int, label: str):
    while i < len(lines) and not FENCE.match(lines[i].strip()):
        i += 1
    if i >= len(lines):
        raise ValueError(f"missing code fence for {label}")
    fence = FENCE.match(lines[i].strip()).group(1)
    i += 1
    buf = []
    closed = False
    while i < len(lines):
        stripped = lines[i].strip()
        if re.fullmatch(rf"{re.escape(fence)}\s*", stripped):
            closed = True
            i += 1
            break
        buf.append(lines[i])
        i += 1
    if not closed:
        raise ValueError(f"unclosed {fence} fence for {label}")
    return "\n".join(buf), i


def safe_path(root: pathlib.Path, rel: str) -> pathlib.Path:
    root_res = root.resolve()
    target = (root_res / rel).resolve()
    try:
        target.relative_to(root_res)
    except ValueError:
        raise ValueError(f"path escapes project root: {rel}")
    return target


def normalize_rel(p: str) -> str:
    return p.replace("\\", "/")


def unique_dest(rel: str, root: pathlib.Path, files: dict, deleted: set) -> str:
    """Append _2, _3, _4... only when a destination name collision exists."""
    rel = normalize_rel(rel)
    p = pathlib.PurePosixPath(rel)
    stem, suffix = p.stem, p.suffix
    parent = p.parent

    def exists_virtual(cand: str) -> bool:
        if cand in files:
            return True
        if cand in deleted:
            return False
        return safe_path(root, cand).exists()

    if not exists_virtual(rel):
        return rel

    n = 2
    while True:
        cand_name = f"{stem}_{n}{suffix}"
        cand = str(parent / cand_name) if str(parent) != "." else cand_name
        if not exists_virtual(cand):
            return cand
        n += 1


def offset(text: str, line: int, col: int) -> int:
    starts = [0] + [m.end() for m in re.finditer("\n", text)]
    if line < 0 or line >= len(starts):
        raise ValueError(f"line {line} out of range")
    return starts[line] + col


def find_one(text: str, needle: str) -> int:
    if not needle:
        raise ValueError("Find target cannot be empty")
    n = text.count(needle)
    if n != 1:
        raise ValueError(f"Find {needle[:60]!r} matched {n} times (need exactly 1)")
    return text.index(needle)


def parse(md: str):
    lines = md.split("\n")
    i = 0
    steps = []
    while i < len(lines):
        line_no = i + 1
        raw_line = lines[i].strip()
        i += 1
        if not raw_line:
            continue
        if raw_line == "[End]":
            break
        m = OP.match(raw_line)
        if not m:
            continue
        kind, sub, path, rest = m.groups()
        path = normalize_rel(path)
        rest = rest.strip()
        code = None
        find_code = None

        if kind == "New":
            code, i = read_fence(lines, i, f"line {line_no} {path}")
        elif sub == "AddAt":
            if re.fullmatch(r"\[(?:After|Before)\]", rest):
                find_code, i = read_fence(
                    lines, i, f"line {line_no} {path} [AddAt Find]"
                )
                code, i = read_fence(lines, i, f"line {line_no} {path} [AddAt Code]")
            else:
                code, i = read_fence(lines, i, f"line {line_no} {path}")
        elif sub == "ReplaceWith":
            find_code, i = read_fence(lines, i, f"line {line_no} {path} [Find]")
            code, i = read_fence(lines, i, f"line {line_no} {path} [ReplaceWith]")

        steps.append((line_no, kind, sub, path, rest, code, find_code))
    return steps


def apply(steps, root: pathlib.Path):
    files = {}
    originals = {}
    crlf = {}
    deleted = set()
    counts = {
        "new": 0,
        "delete": 0,
        "rename": 0,
        "move": 0,
        "duplicate": 0,
        "add_at": 0,
        "replace": 0,
        "delete_from": 0,
    }

    def load(p: str) -> str:
        if p not in files:
            fp = safe_path(root, p)
            if not fp.exists():
                raise ValueError(f"missing file {p}")
            raw = fp.read_bytes().decode("utf-8")
            crlf[p] = "\r\n" in raw
            norm = raw.replace("\r\n", "\n")
            originals[p] = norm
            files[p] = norm
        return files[p]

    for idx, (line_no, kind, sub, path, rest, code, find_code) in enumerate(
        steps, start=1
    ):
        op_label = f"{kind}:{sub}" if sub else kind
        try:
            safe_path(root, path)
            if kind == "New":
                fp = safe_path(root, path)
                if fp.exists():
                    raw = fp.read_bytes().decode("utf-8", "ignore")
                    crlf[path] = "\r\n" in raw
                    originals.setdefault(path, raw.replace("\r\n", "\n"))
                else:
                    crlf[path] = False
                    originals.setdefault(path, None)
                files[path] = code
                deleted.discard(path)
                counts["new"] += 1
            elif kind == "Delete":
                fp = safe_path(root, path)
                if path not in originals:
                    originals[path] = (
                        fp.read_bytes().decode("utf-8", "ignore").replace("\r\n", "\n")
                        if fp.exists()
                        else None
                    )
                files.pop(path, None)
                deleted.add(path)
                counts["delete"] += 1
            elif kind in ("Rename", "Move"):
                m = re.fullmatch(rf"(?:\[To\])?\[{TICK_STR}\]", rest)
                if not m:
                    raise ValueError(f"bad {kind} target: {rest!r}")
                dst = normalize_rel(m[1])
                safe_path(root, dst)
                content = load(path)
                files.pop(path, None)
                deleted.add(path)
                crlf[dst] = crlf.get(path, False)
                originals.setdefault(dst, None)
                files[dst] = content
                deleted.discard(dst)
                counts["rename" if kind == "Rename" else "move"] += 1
            elif kind == "Duplicate":
                content = load(path)
                if not rest:
                    dst = unique_dest(path, root, files, deleted)
                else:
                    m = re.fullmatch(rf"\[To\[{TICK_STR}\]\]", rest) or re.fullmatch(
                        rf"\[To\]\[{TICK_STR}\]", rest
                    )
                    if not m:
                        raise ValueError(f"bad Duplicate target: {rest!r}")
                    dst = unique_dest(m[1], root, files, deleted)
                safe_path(root, dst)
                crlf[dst] = crlf.get(path, False)
                originals.setdefault(dst, None)
                files[dst] = content
                deleted.discard(dst)
                counts["duplicate"] += 1
            elif sub == "AddAt":
                t = load(path)
                m = re.fullmatch(r"\[(\d+):(\d+)\]", rest)
                if m:
                    o = offset(t, int(m[1]), int(m[2]))
                    files[path] = t[:o] + code + t[o:]
                else:
                    m = re.fullmatch(r"\[(After|Before)\]", rest)
                    if not m:
                        raise ValueError(f"bad AddAt target: {rest!r}")
                    needle = find_code if find_code is not None else ""
                    at = find_one(t, needle)
                    if m[1] == "After":
                        e = t.find("\n", at)
                        e = len(t) if e < 0 else e
                        files[path] = t[:e] + "\n" + code + t[e:]
                    else:
                        s = t.rfind("\n", 0, at) + 1
                        files[path] = t[:s] + code + "\n" + t[s:]
                counts["add_at"] += 1
            elif sub == "ReplaceWith":
                t = load(path)
                needle = find_code if find_code is not None else ""
                at = find_one(t, needle)
                files[path] = t[:at] + code + t[at + len(needle) :]
                counts["replace"] += 1
            elif sub == "DeleteFrom":
                t = load(path)
                m = re.fullmatch(r"\[(\d+):(\d+)-(\d+):(\d+)\]", rest)
                if m:
                    a, b = offset(t, int(m[1]), int(m[2])), offset(
                        t, int(m[3]), int(m[4])
                    )
                else:
                    m = re.fullmatch(
                        rf"\[First\[Find\[{TICK_STR}\]\]-\[Last\[Find\[{TICK_STR}\]\]\]\]",
                        rest,
                    )
                    if not m:
                        raise ValueError(f"bad DeleteFrom target: {rest!r}")
                    s1, s2 = m[1], m[2]
                    if s1 not in t or s2 not in t:
                        raise ValueError(
                            f"DeleteFrom anchor not found: {s1[:40]!r} / {s2[:40]!r}"
                        )
                    a = t.rfind("\n", 0, t.index(s1)) + 1
                    b = t.find("\n", t.rindex(s2))
                    b = len(t) if b < 0 else b + 1
                files[path] = t[:a] + t[b:]
                counts["delete_from"] += 1
            else:
                raise ValueError(f"unknown operation: {kind} / {sub}")
        except ValueError as e:
            raise ValueError(
                f"step #{idx} (line {line_no}) [{op_label}] {path}: {e}"
            ) from e

    return files, originals, crlf, deleted, counts


def print_diff(files, originals, deleted):
    for p in sorted(set(files.keys()) | deleted):
        old = originals.get(p)
        new = files.get(p)
        if p in deleted:
            if old is None:
                continue
            diff = difflib.unified_diff(
                old.splitlines(keepends=True),
                [],
                fromfile=f"a/{p}",
                tofile="/dev/null",
            )
        elif old is None:
            diff = difflib.unified_diff(
                [],
                new.splitlines(keepends=True),
                fromfile="/dev/null",
                tofile=f"b/{p}",
            )
        elif old != new:
            diff = difflib.unified_diff(
                old.splitlines(keepends=True),
                new.splitlines(keepends=True),
                fromfile=f"a/{p}",
                tofile=f"b/{p}",
            )
        else:
            continue
        sys.stdout.writelines(diff)


def main():
    flags = {a for a in sys.argv[1:] if a.startswith("--")}
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    dry = "--dry" in flags
    detail = ("--detail" in flags) or ("--full" in flags)
    if not args:
        sys.exit("usage: .apply.py <patch.md> [project_root] [--dry] [--detail|--full]")
    md = pathlib.Path(args[0]).read_text(encoding="utf-8")
    root = pathlib.Path(args[1] if len(args) > 1 else ".")
    try:
        steps = parse(md)
        files, originals, crlf, deleted, counts = apply(steps, root)
    except ValueError as e:
        sys.exit(f"FAILED, nothing written: {e}")

    print(
        f"{len(steps)} steps ok | "
        f'New: {counts["new"]}, '
        f'Delete: {counts["delete"]}, '
        f'Rename: {counts["rename"]}, '
        f'Move: {counts["move"]}, '
        f'Duplicate: {counts["duplicate"]}, '
        f'AddAt: {counts["add_at"]}, '
        f'ReplaceWith: {counts["replace"]}, '
        f'DeleteFrom: {counts["delete_from"]} '
        f"-> {len(files)} files written, {len(deleted)} deleted"
    )
    if dry:
        if detail:
            print_diff(files, originals, deleted)
        return
    for p, t in files.items():
        fp = safe_path(root, p)
        fp.parent.mkdir(parents=True, exist_ok=True)
        fp.write_bytes((t.replace("\n", "\r\n") if crlf.get(p) else t).encode("utf-8"))
    for p in deleted:
        safe_path(root, p).unlink(missing_ok=True)


if __name__ == "__main__":
    main()
