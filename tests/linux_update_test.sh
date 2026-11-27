#!/bin/sh
# Offline transaction test. Downloads are replaced with local release fixtures.
set -eu
export HOME=$(mktemp -d)
trap 'rm -rf "$HOME"' EXIT
export XDG_DATA_HOME="$HOME/data" FIXTURES="$HOME/files"
root=$XDG_DATA_HOME/quotabar
initial=$root/initial
mkdir -p "$initial/bin" "$initial/share/quotabar" "$FIXTURES" "$HOME/mock"
install -m755 "$1" "$initial/share/quotabar/update-user.sh"
touch "$initial/bin/codex-quota-bar"; chmod +x "$initial/bin/codex-quota-bar"
if [ "$#" -eq 3 ]; then install -m755 "$2" "$initial/bin/codex-quota-bar"; fi
ln -s "$initial" "$root/current"
openssl genrsa -out "$HOME/key" 2048 2>/dev/null
openssl pkey -in "$HOME/key" -pubout -out "$initial/share/quotabar/update.pub"
case $(uname -m) in x86_64) arch=x64;; aarch64) arch=arm64;; *) exit 77;; esac
cd "$FIXTURES"
file=QuotaBar-linux-$arch.tar.gz
tar czf "$file" -C "$initial" .
if [ "$#" -eq 3 ]; then
    cp -a "$initial" "$HOME/candidate"
    install -m755 "$3" "$HOME/candidate/bin/codex-quota-bar"
    tar czf "$file" -C "$HOME/candidate" .
fi
{ echo '# build-2'; sha256sum "$file"; } > SHA256SUMS.txt
openssl dgst -sha256 -sign "$HOME/key" -out SHA256SUMS.sig SHA256SUMS.txt
cat > "$HOME/mock/curl" <<'EOF'
#!/bin/sh
while [ "$1" != '-o' ]; do shift; done
cp "$FIXTURES/${3##*/}" "$2"
EOF
chmod +x "$HOME/mock/curl"
export PATH="$HOME/mock:$PATH"
mv "$file" valid; printf corrupt > "$file"
if "$initial/share/quotabar/update-user.sh" 2; then exit 1; fi
test "$(readlink "$root/current")" = "$initial"
mv valid "$file"
cat > "$HOME/mock/mv" <<'EOF'
#!/bin/sh
if [ "$1" = '-Tf' ] && [ "$2" = next ]; then exit 1; fi
exec /bin/mv "$@"
EOF
chmod +x "$HOME/mock/mv"
if "$initial/share/quotabar/update-user.sh" 2; then exit 1; fi
test -d "$root/build-2"
test "$(readlink "$root/current")" = "$initial"
printf stale > "$root/build-2/bin/codex-quota-bar"
/bin/mv "$HOME/mock/mv" "$HOME/disabled-mv"
mv SHA256SUMS.sig valid.sig; printf invalid > SHA256SUMS.sig
if "$initial/share/quotabar/update-user.sh" 2; then exit 1; fi
test "$(readlink "$root/current")" = "$initial"
mv valid.sig SHA256SUMS.sig
"$initial/share/quotabar/update-user.sh" 2
test "$(readlink "$root/current")" != "$initial"
cmp "$root/current/bin/codex-quota-bar" "${3:-$initial/bin/codex-quota-bar}"
test "$(cat "$root/build-2/bin/codex-quota-bar")" = stale
