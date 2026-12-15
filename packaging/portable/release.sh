#!/usr/bin/env bash
# Build every portable package and publish them as a GitHub release; the version counts up by itself.
#   packaging/portable/release.sh [--dry-run]
# Versions are v0.1.N: N is one more than the highest v0.1.* tag of the repository (v0.1.0 for the first). The
# repository is the one `gh` finds for the "origin" remote; the release is made from the current commit, which must be
# pushed and clean. Needs podman, the Android SDK (see build.sh) and an authenticated `gh`.
set -euo pipefail
cd "$(dirname "$0")/../.."
MAJOR_MINOR=0.1
DRY=${1:-}
[[ -z $(git status --porcelain) ]] || { echo "uncommitted changes: commit first" >&2; exit 1; }
git fetch -q --tags origin
last=$(git tag --list "v$MAJOR_MINOR.*" | sed "s/^v$MAJOR_MINOR\.//" | sort -n | tail -1)
n=$(( ${last:--1} + 1 ))
VERSION=$MAJOR_MINOR.$n
TAG=v$VERSION
echo "release $TAG from $(git rev-parse --short HEAD)"
if [[ $DRY != --dry-run ]]; then
    git ls-remote --exit-code origin "refs/heads/$(git branch --show-current)" >/dev/null || { echo "branch not pushed" >&2; exit 1; }
    [[ $(git rev-parse HEAD) == $(git ls-remote origin "refs/heads/$(git branch --show-current)" | cut -f1) ]] \
        || { echo "push first: the remote branch is not at HEAD" >&2; exit 1; }
fi
BIING_VERSION=$VERSION packaging/portable/build.sh all
OUT=extracted/portable/out
files=("$OUT"/Biing-$VERSION-*)
(cd "$OUT" && sha256sum Biing-$VERSION-* > SHA256SUMS-$VERSION.txt)
files+=("$OUT/SHA256SUMS-$VERSION.txt")
printf '%s\n' "${files[@]}"
[[ $DRY == --dry-run ]] && exit 0
git tag -a "$TAG" -m "Biing! (open engine) $VERSION"
git push -q origin "$TAG"
gh release create "$TAG" "${files[@]}" --title "Biing! $VERSION" --notes-file - <<NOTES
Portable builds of the open Biing! engine. **No game files are included**: you need your own copy of the game, which
goes into the \`game\` folder next to the program (see PLAYING.txt in each package).

| File | For |
|---|---|
| \`Biing-$VERSION-linux-x86_64.tar.gz\` | Linux (x86-64) |
| \`Biing-$VERSION-windows-x86_64.zip\` | Windows (x86-64) |
| \`Biing-$VERSION-windows-setup.exe\` | Windows installer that unpacks your own GOG copy |
| \`Biing-$VERSION-android.apk\` | Android (signed with a debug key) |
| \`Biing-$VERSION-switch.zip\` | Nintendo Switch (homebrew) |
| \`Biing-$VERSION-miyoo-flip-knulli.zip\` | Miyoo Flip with Knulli |
| \`Biing-$VERSION-miyoo-mini-onion.zip\` | Miyoo Mini / Mini Plus with OnionOS |

Only the Linux, Mini Plus and Flip builds have been started on a real device so far; see KNOWN-LIMITATIONS.md.
The source of this release is the tag $TAG. Checksums: SHA256SUMS-$VERSION.txt.
NOTES
