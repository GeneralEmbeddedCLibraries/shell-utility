#!/usr/bin/env bash
# Makes the key that signs the apt repository. Run it once, by hand.
#
#   make_apt_key.sh <file for the private key>
#
# The file goes into the GitHub secret APT_SIGNING_KEY and into a safe place
# as a backup. Never commit it. With a new key every user must add the
# repository again.
set -euo pipefail
umask 077

file=${1:?give a file name for the private key}
[ ! -e "$file" ] || { echo "$file exists already"; exit 1; }

GNUPGHOME=$(mktemp -d)
export GNUPGHOME
trap 'gpgconf --kill all; rm -rf "$GNUPGHOME"' EXIT

# No passphrase: GitHub signs without a person. No expiry: installed copies
# would stop updating on that day.
gpg --batch --quiet --passphrase '' --quick-generate-key "Shell utility packages" rsa4096 sign never
gpg --batch --armor --export-secret-keys > "$file"

echo "Private key written to $file"
