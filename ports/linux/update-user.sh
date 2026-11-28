#!/bin/sh
# Only the documented per-user symlink layout opts in to self-update.
set -eu
umask 077
root=${XDG_DATA_HOME:-$HOME/.local/share}/quotabar
self=$(readlink -f "$0")
[ "$(id -u)" != 0 ] && [ "$self" = "$(readlink -f "$root/current/share/quotabar/update-user.sh")" ] || exit 1
key=$root/current/share/quotabar/update.pub
[ -f "$key" ] && [ -L "$root/current" ] || exit 1
case ${1:-} in ''|0*|*[!0-9]*) exit 1;; esac
case $(uname -m) in x86_64) arch=x64;; aarch64) arch=arm64;; *) exit 1;; esac
tag=build-$1
file=QuotaBar-linux-$arch.tar.gz
dest=$root/$tag
exec 9>"$root/update.lock"
flock -n 9 || exit 1
[ ! "$dest" -ef "$root/current" ] || exit 1
tmp=$(mktemp -d "$root/.update.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
download() {
    state=${XDG_STATE_HOME:-$HOME/.local/state}/codex-quota-bar
    if [ -e "$state/proxy.conf" ] || [ -e "$state/proxy.enabled" ]; then
        "$root/current/bin/codex-quota-bar" --download-user-update "${tag#build-}" "$1" > "$1"
    else
        curl --proto '=https' --proto-redir '=https' --fail --location --silent --show-error --max-time 180 -o "$1" "https://github.com/Xoma163/quota-bar/releases/download/$tag/$1"
    fi
}
download SHA256SUMS.txt
download SHA256SUMS.sig
openssl dgst -sha256 -verify "$key" -signature SHA256SUMS.sig SHA256SUMS.txt
[ "$(head -n 1 SHA256SUMS.txt)" = "# $tag" ] || exit 1
awk -v f="$file" '$2==f && length($1)==64 && $1 !~ /[^0-9a-f]/ {print $1 "  " f; n++} END {exit n!=1}' SHA256SUMS.txt > expected
download "$file"
sha256sum --check expected
mkdir package
tar --no-same-owner -xzf "$file" -C package
test -x package/bin/codex-quota-bar && test -x package/share/quotabar/update-user.sh && test -s package/share/quotabar/update.pub
if [ -e "$dest" ] || [ -L "$dest" ]; then
    dest=$(mktemp -d "$root/$tag.XXXXXX")
fi
ln -s "$dest" next
mv -T package "$dest"
mv -Tf next "$root/current"
