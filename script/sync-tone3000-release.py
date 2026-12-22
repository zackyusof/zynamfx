#!/usr/bin/env python3
"""Merge a new stable TONE3000 release and advance the zynamfx v2 patch version."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import subprocess


TAG_RE = re.compile(r"v[0-9]+\.[0-9]+\.[0-9]+\Z")
VERSION_RE = re.compile(r"([0-9]+)\.([0-9]+)\.([0-9]+)\Z")
AUTO_RESOLVABLE_CONFLICTS = {"README.md", "VERSION"}
UPSTREAM_URL = os.environ.get("ZYN_UPSTREAM_URL", "https://github.com/tone-3000/tone3000-plugin.git")
MAX_REPORTED_CONFLICTS = 8


def git(*args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(["git", *args], check=check, text=True, capture_output=True)


def bump_version(value: str) -> str:
    match = VERSION_RE.fullmatch(value.strip())
    if match is None or int(match.group(1)) != 2:
        raise ValueError(f"Expected a zynamfx 2.x.y version, got {value!r}")
    major, minor, patch = map(int, match.groups())
    return f"{major}.{minor}.{patch + 1}"


def unexpected_conflicts(conflicts: list[str]) -> list[str]:
    """Return conflicted paths that cannot be auto-resolved to the current branch."""
    return [path for path in conflicts if path not in AUTO_RESOLVABLE_CONFLICTS]


def conflict_summary(conflicts: list[str]) -> str:
    shown = ", ".join(conflicts[:MAX_REPORTED_CONFLICTS])
    remaining = len(conflicts) - MAX_REPORTED_CONFLICTS
    return shown + (f" (+{remaining} more)" if remaining > 0 else "")


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8").strip()


def write_upstream_doc(path: Path, tag: str, sha: str) -> None:
    path.write_text(
        "# Upstream baseline\n\n"
        f"zynamfx Version 2 is based on the TONE3000 plugin **{tag}** release, "
        f"commit [`{sha}`](https://github.com/tone-3000/tone3000-plugin/commit/{sha}). "
        "The pinned release tag and commit are recorded in `.github/upstream-release` "
        "and `.github/upstream-sha`.\n\n"
        "The release workflow checks for newer stable TONE3000 plugin releases once each day. "
        "It merges a new upstream release only when it is a descendant of the recorded baseline "
        "and the merge is clean apart from the app version and project README. A release that "
        "conflicts, or a branch that does not carry the recorded baseline in its history, is "
        "reported as needing a manual sync; it is synced in the source repository and published "
        "from there. Each successful sync advances zynamfx's patch version and records the "
        "upstream tag and commit here.\n\n"
        "zynamfx is an independent derivative and does not claim to be an official TONE3000 build. "
        "Upstream notices are preserved; see [LICENSE-SCOPE.md](LICENSE-SCOPE.md).\n",
        encoding="utf-8",
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True, help="stable upstream release tag, e.g. v0.0.13")
    args = parser.parse_args()
    if TAG_RE.fullmatch(args.tag) is None:
        parser.error("upstream release tag must have the form vX.Y.Z")

    repo = Path.cwd()
    git("remote", "add", "upstream", UPSTREAM_URL, check=False)
    fetch = git("fetch", "--no-tags", "upstream", f"refs/tags/{args.tag}:refs/tags/upstream/{args.tag}", check=False)
    if fetch.returncode:
        raise RuntimeError("Could not fetch the requested TONE3000 release tag")
    target = git("rev-parse", f"refs/tags/upstream/{args.tag}^{{commit}}").stdout.strip()
    if re.fullmatch(r"[0-9a-f]{40,64}", target) is None:
        raise RuntimeError("Fetched upstream tag did not resolve to a commit")

    marker = repo / ".github/upstream-sha"
    pinned = read(marker)
    if re.fullmatch(r"[0-9a-f]{40,64}", pinned) is None:
        raise RuntimeError("The recorded upstream commit is malformed")
    current_head = git("rev-parse", "HEAD").stdout.strip()
    current_version = read(repo / "VERSION")

    def emit(changed: bool, *, commit: str | None = None, version: str | None = None,
             manual: bool = False, reason: str = "") -> int:
        payload = {
            "changed": changed,
            "commit": commit or current_head,
            "version": version or current_version,
            "upstream_tag": args.tag,
            "upstream_sha": target,
        }
        if manual:
            payload["manual_sync_required"] = True
            payload["reason"] = reason
        print(json.dumps(payload))
        return 0

    if target == pinned:
        return emit(False)

    pinned_reachable = git("merge-base", "--is-ancestor", pinned, target, check=False).returncode == 0
    already_merged = git("merge-base", "--is-ancestor", target, current_head, check=False).returncode == 0
    baseline_in_branch = git("merge-base", "--is-ancestor", pinned, current_head, check=False).returncode == 0

    if not already_merged:
        if not pinned_reachable:
            return emit(False, manual=True, reason=(
                f"The new upstream tag {args.tag} is not a descendant of the recorded baseline {pinned}; "
                "upstream history was rewritten and must be synced manually in the source repository."))
        if not baseline_in_branch:
            return emit(False, manual=True, reason=(
                f"Recorded upstream baseline {pinned} is not an ancestor of HEAD, so this branch does not "
                f"carry upstream history and cannot merge {args.tag}. Merge the upstream release in the "
                "source repository and publish the result."))

    merge_started = False
    try:
        if not already_merged:
            merged = git("merge", "--no-commit", "--no-ff", target, check=False)
            merge_started = (repo / ".git/MERGE_HEAD").exists()
            if merged.returncode:
                conflicts = sorted(set(git("diff", "--name-only", "--diff-filter=U").stdout.splitlines()))
                if not conflicts:
                    raise RuntimeError("Upstream merge failed without reporting conflicts")
                unexpected = unexpected_conflicts(conflicts)
                if unexpected:
                    if merge_started:
                        git("merge", "--abort", check=False)
                        merge_started = False
                    return emit(False, manual=True, reason=(
                        f"Upstream {args.tag} conflicts with {len(unexpected)} file(s): "
                        f"{conflict_summary(unexpected)}. Resolve the merge in the source repository "
                        "and publish the result."))
                for path in conflicts:
                    git("checkout", "--ours", "--", path)
                    git("add", "--", path)

        next_version = bump_version(current_version)
        (repo / "VERSION").write_text(next_version + "\n", encoding="utf-8")
        marker.write_text(target + "\n", encoding="utf-8")
        (repo / ".github/upstream-release").write_text(args.tag + "\n", encoding="utf-8")
        write_upstream_doc(repo / "UPSTREAM.md", args.tag, target)
        git("add", "VERSION", ".github/upstream-sha", ".github/upstream-release", "UPSTREAM.md")
        message = f"Sync TONE3000 {args.tag}; release zynamfx v{next_version}"
        git("commit", "-m", message)
    except Exception:
        if merge_started:
            git("merge", "--abort", check=False)
        raise

    return emit(True, commit=git("rev-parse", "HEAD").stdout.strip(), version=next_version)


if __name__ == "__main__":
    raise SystemExit(main())
