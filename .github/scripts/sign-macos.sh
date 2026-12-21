#!/bin/bash
set -euo pipefail
umask 077
work=$(mktemp -d "${RUNNER_TEMP:-$TMPDIR}/sign.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
if [[ -n "${NOTARY_PROFILE:-}" ]]; then
  notary=(--keychain-profile "$NOTARY_PROFILE")
  identity=${DEVELOPER_ID_SHA1:-$(security find-identity -v -p codesigning | awk '/Developer ID Application:/ {print $2}')}
else
  : "${P12_BASE64:?}" "${P12_PASSWORD:?}" "${API_KEY_BASE64:?}" "${KEY_ID:?}" "${ISSUER_ID:?}"
  keychain="$work/sign.keychain-db"
  password=$(openssl rand -hex 32)
  trap 'security delete-keychain "$keychain" || true; rm -rf "$work"' EXIT
  printf %s "$P12_BASE64" | base64 -D > "$work/sign.p12"
  printf %s "$API_KEY_BASE64" | base64 -D > "$work/AuthKey.p8"
  security create-keychain -p "$password" "$keychain"
  security unlock-keychain -p "$password" "$keychain"
  security import "$work/sign.p12" -k "$keychain" -P "$P12_PASSWORD" -T /usr/bin/codesign
  security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$password" "$keychain" >/dev/null
  security list-keychains -d user -s "$keychain"
  identity=$(security find-identity -v -p codesigning "$keychain" | awk '/Developer ID Application:/ {print $2}')
  notary=(--key "$work/AuthKey.p8" --key-id "$KEY_ID" --issuer "$ISSUER_ID")
fi
[[ "$identity" =~ ^[A-F0-9]{40}$ ]] || { echo "Select one Developer ID Application identity with DEVELOPER_ID_SHA1." >&2; exit 1; }
for target in "$APP"/Contents/Frameworks/*.dylib "$APP"; do
  codesign --force --options runtime --timestamp --sign "$identity" "$target"
done
codesign --verify --deep --strict "$APP"
ditto -c -k --keepParent "$APP" "$work/submit.zip"
xcrun notarytool submit "$work/submit.zip" "${notary[@]}" --wait --timeout 40m \
  --output-format json | tee "$work/result.json"
test "$(plutil -extract status raw "$work/result.json")" = Accepted
xcrun stapler staple "$APP"
xcrun stapler validate "$APP"
codesign --verify --deep --strict "$APP"
