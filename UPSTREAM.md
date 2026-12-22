# Upstream baseline

zynamfx Version 2 is based on the TONE3000 plugin **v0.0.14** release, commit [`39e00606870ef0532c8020a029fde9e1d922106f`](https://github.com/tone-3000/tone3000-plugin/commit/39e00606870ef0532c8020a029fde9e1d922106f). The pinned release tag and commit are recorded in `.github/upstream-release` and `.github/upstream-sha`.

The release workflow checks for newer stable TONE3000 plugin releases once each day. It merges a new upstream release only when it is a descendant of the recorded baseline and the merge is clean apart from the app version and project README. A release that conflicts, or a branch that does not carry the recorded baseline in its history, is reported as needing a manual sync; it is synced in the source repository and published from there. Each successful sync advances zynamfx's patch version and records the upstream tag and commit here.

zynamfx is an independent derivative and does not claim to be an official TONE3000 build. Upstream notices are preserved; see [LICENSE-SCOPE.md](LICENSE-SCOPE.md).
