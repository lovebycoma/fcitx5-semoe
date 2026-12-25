#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
# SPDX-License-Identifier: MIT
"""Write the release notes of an automatic release after an upstream sync.

Compares the layout data before and after the sync and prints Korean release
notes in the form AGENTS.md asks for (one paragraph per change, each starting
with a bold sentence). Used by the sync-upstream workflow.

    release-notes.py OLD.layout NEW.layout --changed
        prints "yes" if the layout differs in more than its comments
    release-notes.py OLD.layout NEW.layout --version 0.1.1 [--previous-tag v0.1.0]
            [--repo owner/name] [--log FILE] [--other-commits N]
        prints the notes
"""

import argparse
import re
import sys

UPSTREAM_URL = "https://github.com/Sinseiki/Semo-e_keyboard"

# Section -> number of leading fields that identify a row (docs/DATA_FORMAT.md).
KEY_FIELDS = {
    "virtual": 1,
    "keys": 4,
    "chord-alias": 1,
    "combine": 3,
    "abbrev": 1,
    "symbol-state": 2,
    "symbol-result": 2,
    "candidates": 1,
}

# What the notes call each kind of data, in the order they are listed.
# Sections that share a label are counted together.
LABELS = [
    ("글쇠 배열", ["keys"]),
    ("낱자 결합 규칙", ["combine", "virtual"]),
    ("약어", ["abbrev"]),
    ("기호 약어 규칙", ["symbol-state", "symbol-result"]),
    ("낱말 후보", ["candidates"]),
    ("모아치기 글쇠 별칭", ["chord-alias"]),
]

MAX_EXAMPLES = 5
MAX_LOG = 10


def read_layout(path):
    """Return (upstream commit, {section: {row key: rest of the row}})."""
    commit = ""
    sections = {}
    name = ""
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("# Source:"):
                commit = line.split()[-1]
            if not line or line.startswith("#"):
                continue
            if line.startswith("[") and line.endswith("]"):
                name = line[1:-1]
                sections.setdefault(name, {})
                continue
            fields = line.split("\t")
            n = KEY_FIELDS.get(name, 1)
            sections.setdefault(name, {})[tuple(fields[:n])] = tuple(fields[n:])
    return commit, sections


def diff(old, new):
    """Return {section: (added, removed, changed)} as lists of row keys."""
    result = {}
    for name in sorted(set(old) | set(new)):
        a, b = old.get(name, {}), new.get(name, {})
        added = [k for k in b if k not in a]
        removed = [k for k in a if k not in b]
        changed = [k for k in b if k in a and a[k] != b[k]]
        if added or removed or changed:
            result[name] = (added, removed, changed)
    return result


def code(text):
    """Text as a Markdown code span (which also keeps @names from notifying)."""
    text = text.replace("\\t", " ").replace("\\n", " ").replace("`", "'").strip()
    return f"`{text}`" if text else ""


def examples(rows, keys):
    shown = [code(rows[k][0]) for k in keys[:MAX_EXAMPLES] if rows[k]]
    shown = [s for s in shown if s]
    if not shown:
        return ""
    more = " 등" if len(keys) > len(shown) else ""
    return f"({', '.join(shown)}{more})"


def describe(changes, new):
    """One Korean phrase per kind of data that changed."""
    phrases = []
    known = set()
    for label, names in LABELS:
        known.update(names)
        added, removed, changed = [], [], []
        for name in names:
            if name in changes:
                a, r, c = changes[name]
                added += [(name, k) for k in a]
                removed += [(name, k) for k in r]
                changed += [(name, k) for k in c]
        if not (added or removed or changed):
            continue
        if names == ["keys"]:
            # One key has a row per state; count the keys, not the rows.
            keys = {k[0] for _, k in added + removed + changed}
            phrases.append(f"{label} 변경 {len(keys)}개")
            continue
        parts = []
        for word, items in (("추가", added), ("삭제", removed), ("변경", changed)):
            if not items:
                continue
            part = f"{word} {len(items)}개"
            if names == ["abbrev"] and word != "삭제":
                part += examples(new["abbrev"], [k for _, k in items])
            parts.append(part)
        phrases.append(f"{label} {'·'.join(parts)}")
    others = sum(len(a) + len(r) + len(c) for n, (a, r, c) in changes.items() if n not in known)
    if others:
        phrases.append(f"그 밖의 데이터 변경 {others}개")
    return phrases


def upstream_log(path):
    """Commit subjects from `git log --oneline` lines in the sync script's output."""
    subjects = []
    if not path:
        return subjects
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.match(r"^[0-9a-f]{7,40} (.+)$", line.rstrip("\n"))
            if m and code(m.group(1)):
                subjects.append(code(m.group(1)))
    return subjects


def notes(args, old_commit, new_commit, phrases):
    out = []
    first = f"**자판 데이터를 세모이 원본 저장소의 `{new_commit[:7]}` 커밋에 맞췄습니다.**"
    if old_commit and old_commit != new_commit:
        first += (
            f" 이전에는 `{old_commit[:7]}` 커밋을 변환한 데이터를 쓰고 있었습니다"
            f"([원본의 변경 보기]({UPSTREAM_URL}/compare/{old_commit}...{new_commit}))."
        )
    first += f" 바뀐 내용은 {', '.join(phrases)}입니다."
    subjects = upstream_log(args.log)
    if subjects:
        more = " 등" if len(subjects) > MAX_LOG else ""
        first += f" 원본 저장소의 변경 기록은 {', '.join(subjects[:MAX_LOG])}{more}입니다."
    first += " 자판을 만들고 다듬어 주시는 신세기 님([ssgi.kr](https://ssgi.kr))께 감사드립니다."
    out.append(first)

    if args.other_commits > 0 and args.previous_tag and args.repo:
        url = f"https://github.com/{args.repo}/compare/{args.previous_tag}...v{args.version}"
        out.append(
            f"**지난 릴리스 뒤에 입력기에 들어간 다른 변경 {args.other_commits}건도 함께 들어 있습니다.**"
            " 자동으로 만든 릴리스라 하나하나 풀어 쓰지 못했습니다."
            f" [{args.previous_tag.lstrip('v')}에서 {args.version}까지의 변경]({url})에서 볼 수 있습니다."
        )

    out.append(
        "**이 릴리스는 사람이 아니라 GitHub Actions가 자동으로 만들었습니다.**"
        " 세모이 원본 저장소가 바뀌었는지 매일 확인해, 바뀌었으면 자판 데이터를 다시 변환하고"
        " 지원하는 모든 시스템에서 빌드와 테스트, 패키지 설치가 통과한 뒤 사람의 검토 없이 바로 게시합니다."
        " 이 글도 자동으로 쓰였습니다. 이전과 다르게 동작하는 것을 찾으면 이슈로 알려 주세요."
    )
    return "\n\n".join(out) + "\n"


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("old")
    p.add_argument("new")
    p.add_argument("--changed", action="store_true")
    p.add_argument("--version")
    p.add_argument("--previous-tag", default="")
    p.add_argument("--repo", default="")
    p.add_argument("--log", default="")
    p.add_argument("--other-commits", type=int, default=0)
    args = p.parse_args()

    old_commit, old = read_layout(args.old)
    new_commit, new = read_layout(args.new)
    changes = diff(old, new)

    if args.changed:
        print("yes" if changes else "no")
        return 0
    if not args.version:
        p.error("--version is required")
    if not changes:
        print("the layout data did not change", file=sys.stderr)
        return 1
    sys.stdout.write(notes(args, old_commit, new_commit, describe(changes, new)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
