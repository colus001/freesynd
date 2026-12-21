#!/bin/bash
# Build from the committed tree only. No local game files or credentials in the ZIP.
set -euo pipefail
cd "$(dirname "$0")/.."
tag=${1:?Usage: ./scripts/release-macos.sh v0.9.0-preview.1}
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+$ ]] || exit 2
[[ $(uname -m) == arm64 ]] || { echo "Apple Silicon required" >&2; exit 1; }
[[ -z $(git status --porcelain) ]] || { echo "Commit changes first" >&2; exit 1; }
repo=$(gh repo view "$(git remote get-url origin)" --json nameWithOwner --jq .nameWithOwner)
sha=$(git rev-parse HEAD)
[[ $(gh api "repos/$repo/commits/master" --jq .sha) == "$sha" ]] || {
  echo "HEAD must match $repo master" >&2; exit 1;
}
[[ -z $(git ls-remote --tags origin "refs/tags/$tag") ]] || { echo "Tag exists: $tag" >&2; exit 1; }
export NOTARY_PROFILE=${NOTARY_PROFILE:-OpenSynd}
xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" --output-format json >/dev/null
out="$PWD/build/releases/$tag"
mkdir -p "$out"
work=$(mktemp -d "${TMPDIR:?}/opensynd.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
git archive "$sha" | tar -xf - -C "$work"
cd "$work"
export APP=build/dist/src/OpenSynd.app
bash .github/scripts/build-macos.sh
version=$(plutil -extract CFBundleLongVersionString raw "$APP/Contents/Info.plist")
[[ "v$version" == "$tag" ]] || { echo "Tag and bundle version disagree" >&2; exit 1; }
diff -qr data "$APP/Contents/Resources/data"
cmp icon/OpenSynd.icns "$APP/Contents/Resources/OpenSynd.icns"
codesign --force --deep --sign - "$APP"
"$APP/Contents/MacOS/OpenSynd" --help | grep -Fx "OpenSynd v$version"
bash .github/scripts/sign-macos.sh
file="OpenSynd-$version-macOS-arm64.zip"
ditto -c -k --keepParent "$APP" "$file"
ditto -x -k "$file" check
codesign --verify --strict --deep check/OpenSynd.app
xcrun stapler validate check/OpenSynd.app
spctl --assess --type execute --verbose check/OpenSynd.app
check/OpenSynd.app/Contents/MacOS/OpenSynd --help | grep -Fx "OpenSynd v$version"
shasum -a 256 "$file" > SHA256SUMS
cp "$file" SHA256SUMS "$out/"
sed "s|@SOURCE@|https://raw.githubusercontent.com/$repo/$sha|g" docs/macOS-preview.md > notes.md
gh release create "$tag" --repo "$repo" --target "$sha" --prerelease \
  --title "OpenSynd $version" "$file" SHA256SUMS --notes-file notes.md
