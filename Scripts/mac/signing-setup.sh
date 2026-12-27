#!/usr/bin/env bash
set -euo pipefail

# Sets up Apple's signature for the Mac version. Works on Linux and on a Mac, needs openssl and gh.
#
#   signing-setup.sh request
#       makes the private key on this computer and prints the request to upload to Apple, at
#       developer.apple.com/account/resources/certificates/add (Developer ID Application, G2 Sub-CA)
#   signing-setup.sh store <developerID_application.cer> <AuthKey_XXXXXXXXXX.p8> <issuer id>
#       puts the certificate and the App Store Connect key into the environment "apple" of the
#       repository, which only its main branch can use
#
# The files stay in ~/.config/ashes-of-heaven-signing. Keep a copy somewhere safe, never in git.
FOLDER="${AH_SIGNING_FOLDER:-$HOME/.config/ashes-of-heaven-signing}"
REPO="${AH_REPO:-sarollahi/AshesOfHeaven}"
KEY="$FOLDER/developer-id.key"
umask 077

fail() { echo "ERROR: $*" >&2; exit 1; }

case "${1:-}" in
  request)
    mkdir -p "$FOLDER"
    [[ -s "$KEY" ]] || openssl genrsa -out "$KEY" 2048 2>/dev/null
    openssl req -new -key "$KEY" -subj "/CN=Ashes of Heaven" -out "$FOLDER/ashes-of-heaven.certSigningRequest"
    echo "$FOLDER/ashes-of-heaven.certSigningRequest"
    ;;
  store)
    [[ $# == 4 ]] || fail "give the certificate, the key and the issuer id."
    certificate="$2"; notary="$3"; issuer="$4"
    [[ -s "$KEY" ]] || fail "$KEY is missing. The certificate works only with the key its request was made with."
    [[ "$(basename "$notary")" =~ ^AuthKey_([A-Z0-9]+)\.p8$ ]] || fail "the key should be called AuthKey_XXXXXXXXXX.p8, as Apple names it."
    id="${BASH_REMATCH[1]}"
    [[ "$issuer" =~ ^[0-9a-f-]{36}$ ]] || fail "'$issuer' is not an issuer id."
    openssl pkey -in "$notary" -noout 2>/dev/null || fail "$notary is not a private key."

    work="$(mktemp -d "$FOLDER/.work.XXXXXX")"
    trap 'rm -rf "$work"' EXIT
    openssl x509 -in "$certificate" -out "$work/certificate.pem" 2>/dev/null || openssl x509 -inform DER -in "$certificate" -out "$work/certificate.pem"
    name="$(openssl x509 -in "$work/certificate.pem" -noout -subject -nameopt multiline | sed -n 's/^ *commonName *= //p')"
    [[ "$name" == "Developer ID Application: "* ]] || fail "this certificate is for '$name', not a Developer ID Application."
    [[ "$(openssl x509 -in "$work/certificate.pem" -noout -pubkey)" == "$(openssl pkey -in "$KEY" -pubout)" ]] || fail "the certificate belongs to another key."
    openssl rand -hex 24 > "$work/password"
    # macOS reads only the older kind of this file.
    openssl pkcs12 -export -inkey "$KEY" -in "$work/certificate.pem" -name "$name" -passout "file:$work/password" \
      -keypbe PBE-SHA1-3DES -certpbe PBE-SHA1-3DES -macalg sha1 -out "$work/signing.p12"

    gh api -X PUT "repos/$REPO/environments/apple" -F 'deployment_branch_policy[protected_branches]=false' -F 'deployment_branch_policy[custom_branch_policies]=true' --silent
    gh api "repos/$REPO/environments/apple/deployment-branch-policies" --jq '.branch_policies[].name' | grep -qx main ||
      gh api -X POST "repos/$REPO/environments/apple/deployment-branch-policies" -f name=main --silent
    base64 < "$work/signing.p12" | tr -d '\n' | gh secret set APPLE_CERTIFICATE -R "$REPO" --env apple
    tr -d '\n' < "$work/password" | gh secret set APPLE_CERTIFICATE_PASSWORD -R "$REPO" --env apple
    gh secret set APPLE_NOTARY_KEY -R "$REPO" --env apple < "$notary"
    printf %s "$id" | gh secret set APPLE_NOTARY_KEY_ID -R "$REPO" --env apple
    printf %s "$issuer" | gh secret set APPLE_NOTARY_ISSUER -R "$REPO" --env apple

    cp "$certificate" "$FOLDER/developer-id.cer"
    [[ "$notary" -ef "$FOLDER/$(basename "$notary")" ]] || mv "$notary" "$FOLDER/"
    echo "Stored for $REPO: $name, valid until $(openssl x509 -in "$work/certificate.pem" -noout -enddate | cut -d= -f2)."
    echo "Your copies are in $FOLDER. Apple gives the key out only once, so keep them safe."
    ;;
  *)
    sed -n '4,14s/^# \{0,1\}//p' "$0"; exit 2
    ;;
esac
