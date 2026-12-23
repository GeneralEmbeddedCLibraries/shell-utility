#!/usr/bin/env bash
# Builds a signed apt repository from .deb files.
#
#   build_apt_repo.sh <folder with .deb files> <output folder> <address>
#
# Signs with the only secret key in the current GNUPGHOME (made by
# scripts/make_apt_key.sh). The .github/workflows/apt.yml workflow runs this
# and publishes the output folder on GitHub Pages.
set -euo pipefail
umask 022

debs=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")
url=${3%/}

[ -z "$(ls -A "$out")" ] || { echo "$out is not empty"; exit 1; }

key=$(gpg --batch --list-secret-keys --with-colons | awk -F: '$1 == "fpr" { print $10; exit }')
[ -n "$key" ] || { echo "No signing key"; exit 1; }

mkdir -p "$out/pool/main" "$out/dists/stable/main/binary-amd64"
cp "$debs"/*.deb "$out/pool/main/"

cd "$out"
dpkg-scanpackages --multiversion pool/main > dists/stable/main/binary-amd64/Packages
gzip -9nk dists/stable/main/binary-amd64/Packages

(
    cd dists/stable
    cat <<RELEASE
Origin: Shell utility
Label: Shell utility
Suite: stable
Codename: stable
Date: $(LC_ALL=C date -Ru)
Architectures: amd64
Components: main
SHA256:
RELEASE
    for file in main/binary-amd64/Packages main/binary-amd64/Packages.gz; do
        echo " $(sha256sum "$file" | cut -d' ' -f1) $(stat -c %s "$file") $file"
    done
) > "$out/Release.new"
mv "$out/Release.new" dists/stable/Release

gpg --batch --yes --local-user "$key" --digest-algo SHA512 --clearsign -o dists/stable/InRelease dists/stable/Release
gpg --batch --yes --local-user "$key" --digest-algo SHA512 --armor --detach-sign -o dists/stable/Release.gpg dists/stable/Release

# The one file a user adds: it holds the address and the public key
{
    printf 'Types: deb\nURIs: %s\nSuites: stable\nComponents: main\nArchitectures: amd64\nSigned-By:\n' "$url"
    gpg --batch --armor --export "$key" | sed 's/^$/./; s/^/ /'
} > shell-utility.sources

cat > index.html <<HTML
<!DOCTYPE html>
<html lang="en">
<head><meta charset="utf-8"><title>Shell utility for Ubuntu</title></head>
<body style="font-family: sans-serif; max-width: 60em; margin: 2em auto; padding: 0 1em">
<h1>Shell utility for Ubuntu</h1>
<p>Ubuntu 24.04 and 26.04, 64-bit. Add the repository once and install:</p>
<pre>sudo wget -O /etc/apt/sources.list.d/shell-utility.sources $url/shell-utility.sources
sudo apt update
sudo apt install shell-utility</pre>
<p>New versions then come with the normal system updates.</p>
</body>
</html>
HTML
touch .nojekyll

echo "Repository with $(ls pool/main | wc -l) package(s), signed by $key"
