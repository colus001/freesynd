#!/bin/bash
# Build and notarize locally, then publish all platforms from the same commit.
set -euo pipefail
cd "$(dirname "$0")/.."
tag=${1:?Usage: ./scripts/release.sh v0.9.0-preview.4}
sha=$(git rev-parse HEAD)
repo=$(gh repo view "$(git remote get-url origin)" --json nameWithOwner --jq .nameWithOwner)
run=$(gh run list --repo "$repo" --workflow desktop.yml --branch master --commit "$sha" \
  --limit 1 --json databaseId --jq '.[0].databaseId // empty')
[[ -n "$run" ]] || { echo "Run desktop.yml for $sha first" >&2; exit 1; }
./scripts/release-macos.sh "$tag"
if [[ $(gh run view "$run" --repo "$repo" --json conclusion --jq .conclusion) != success ]]; then
  gh run watch "$run" --repo "$repo" --exit-status --interval 15
fi
[[ $(gh run view "$run" --repo "$repo" --json conclusion --jq .conclusion) == success ]]
[[ $(git rev-parse HEAD) == "$sha" ]] || { echo "HEAD changed during build" >&2; exit 1; }
out="$PWD/build/releases/$tag"
temp=$(mktemp -d "${TMPDIR:?}/desktop.XXXXXXXX")
trap 'rm -rf "$temp"' EXIT
gh run download "$run" --repo "$repo" --dir "$temp"
base="OpenSynd-${tag#v}"
cp "$temp/windows-x64/$base-windows-x64.zip" \
   "$temp/linux-ubuntu-24.04/$base-linux-amd64.deb" \
   "$temp/linux-ubuntu-24.04-arm/$base-linux-arm64.deb" "$out/"
git show "$sha:docs/preview.md" | sed "s|@SOURCE@|https://raw.githubusercontent.com/$repo/$sha|g" > "$temp/notes.md"
cd "$out"
files=("$base-macOS-universal.zip" "$base-windows-x64.zip" "$base-linux-amd64.deb" "$base-linux-arm64.deb")
shasum -a 256 "${files[@]}" > SHA256SUMS
gh release create "$tag" --repo "$repo" --target "$sha" --prerelease \
  --title "OpenSynd ${tag#v}" "${files[@]}" SHA256SUMS --notes-file "$temp/notes.md"
