#!/usr/bin/env bash
set -euo pipefail

# Gets a GitHub Mac ready to sign: puts the certificate into a keychain of its own and tells
# make-installer.sh about it through $GITHUB_ENV. Without the secrets it does nothing, and the game
# gets a signature that names nobody.
if [[ -z "${APPLE_CERTIFICATE:-}" ]]; then
  echo "::notice::No signing certificate here, so macOS will ask the player to allow the game."
  exit 0
fi
umask 077
folder="$(mktemp -d "${RUNNER_TEMP:-/tmp}/signing.XXXXXX")"
keychain="$folder/signing.keychain-db"
password="$(openssl rand -hex 24)"
security create-keychain -p "$password" "$keychain"
security set-keychain-settings -lut 21600 "$keychain"
security unlock-keychain -p "$password" "$keychain"

base64 --decode <<< "$APPLE_CERTIFICATE" > "$folder/signing.p12"
security import "$folder/signing.p12" -k "$keychain" -P "$APPLE_CERTIFICATE_PASSWORD" -f pkcs12 -T /usr/bin/codesign >/dev/null
rm "$folder/signing.p12"
# Apple's own certificate between this one and the root. Many Macs have it already and refuse a second
# one; whether the chain is whole shows below.
curl -fsSL --retry 5 -o "$folder/between.cer" https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer
security import "$folder/between.cer" -k "$keychain" >/dev/null 2>&1 || true
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$password" "$keychain" >/dev/null
security list-keychains -d user -s "$keychain" $(security list-keychains -d user | tr -d '"')

identity="$(security find-identity -v -p codesigning "$keychain" | awk '/Developer ID Application/ { print $2; exit }')"
[[ -n "$identity" ]] || { security find-identity -p codesigning "$keychain"; echo "::error::The certificate cannot be used for signing."; exit 1; }
printf '%s\n' "$APPLE_NOTARY_KEY" > "$folder/notary.p8"
{
  echo "AH_SIGN_IDENTITY=$identity"
  echo "AH_NOTARY_KEY=$folder/notary.p8"
  echo "AH_NOTARY_KEY_ID=$APPLE_NOTARY_KEY_ID"
  echo "AH_NOTARY_ISSUER=$APPLE_NOTARY_ISSUER"
} >> "$GITHUB_ENV"
echo "Ready to sign."
