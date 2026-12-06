#!/usr/bin/env bash
# Smoke-test a host archive on a clean Debian system that has only the packages
# its manifest names, at the manifest's versions: install the archive into /opt,
# check that the loader finds every shared library, and verify a small program
# (on amd64 also a -m32 one). The report must carry the manifest's SVF commit and LLVM version.
#
# Usage: smoke-test-host-archive.sh <platform> <archive> [base image]
set -euo pipefail

platform="$1"
archive="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
base="${3:-docker.io/library/debian:trixie-slim}"

manifest="$(tar -xzOf "$archive" svf/manifest.json)"
llvm_major="$(jq -r '.llvm_version | split(".")[0]' <<< "$manifest")"
packages="$(jq -r '.runtime.packages | to_entries | map("\(.key)=\(.value)") | join(" ")' <<< "$manifest")"
libraries="$(jq -r '.runtime.libraries | keys | join(" ")' <<< "$manifest")"

report="$(mktemp)"
trap 'rm -f "$report"' EXIT

podman run --rm --platform "$platform" \
    -e "LLVM_MAJOR=$llvm_major" -e "PACKAGES=$packages" -e "LIBRARIES=$libraries" \
    -v "$archive:/archive.tar.gz:ro" "$base" sh -ec '
exec 3>&1 1>&2
. /etc/os-release
apt-get update -q
apt-get install -y -q --no-install-recommends ca-certificates curl
curl --fail --silent --show-error --location https://apt.llvm.org/llvm-snapshot.gpg.key \
    -o /usr/share/keyrings/llvm-snapshot.asc
echo "deb [signed-by=/usr/share/keyrings/llvm-snapshot.asc] https://apt.llvm.org/$VERSION_CODENAME/ llvm-toolchain-$VERSION_CODENAME-$LLVM_MAJOR main" \
    > /etc/apt/sources.list.d/llvm.list
apt-get update -q
# shellcheck disable=SC2086
apt-get install -y -q --no-install-recommends $PACKAGES
tar -xzf /archive.tar.gz -C /opt
test "$(ls /opt)" = svf
PATH=/opt/svf/bin:/usr/lib/llvm-$LLVM_MAJOR/bin:$PATH
missing="$(ldd /opt/svf/bin/svf-verifier | grep -F "not found" || true)"
if [ -n "$missing" ]; then
    echo "unresolved libraries: $missing"
    exit 1
fi
for library in $LIBRARIES; do
    ldd /opt/svf/bin/svf-verifier | grep -q -F "$library" || { echo "ldd does not list $library"; exit 1; }
done
# ILP32: on amd64, clang -m32 must compile with the manifest packages (libc6-dev-i386).
if [ "$(dpkg --print-architecture)" = amd64 ]; then
    cd "$(mktemp -d)"
    cat > t.c <<EOF
#include <stdio.h>
#include <string.h>
#include <verifier.h>
int main(void)
{
    char buf[8];
    strcpy(buf, "abc");
    verifier_assert(sizeof(long) == 4 && sizeof(void *) == 4);
    return (int)strlen(buf);
}
EOF
    clang -m32 -I/opt/svf/include -g -S -emit-llvm -Xclang -disable-O0-optnone -fno-discard-value-names t.c -o t.raw.ll
    opt -S -p=mem2reg t.raw.ll -o t.ll
    grep -q "^target triple = \"i386-" t.ll
    svf-verifier -property=reach t.ll 2>/dev/null >&3
fi
cd "$(mktemp -d)"
cat > t.c <<EOF
#include <string.h>
#include <verifier.h>
int main(void)
{
    char buf[8];
    strcpy(buf, "abc");
    int x = 1;
    verifier_assert(x == 1);
    int a[4];
    a[2] = x;
    return a[2] + (int)strlen(buf);
}
EOF
clang -I/opt/svf/include -g -S -emit-llvm -Xclang -disable-O0-optnone -fno-discard-value-names t.c -o t.raw.ll
opt -S -p=mem2reg t.raw.ll -o t.ll
svf-verifier -property=reach,overflow t.ll 2>/dev/null >&3
' > "$report"

# The output holds the -m32 report first on amd64, then the main report.
jq -e -s --argjson manifest "$manifest" '
    last
    | .status == "ok"
    and .properties.reach == "proved"
    and (.sites | length) > 0
    and .svf_commit == $manifest.svf_commit
    and .llvm_version == $manifest.llvm_version
' "$report" > /dev/null || { jq . "$report"; echo "host archive check failed" >&2; exit 1; }
if [ "${platform#linux/}" = amd64 ]; then
    jq -e -s 'length == 2 and (first | .status == "ok" and .properties.reach == "proved")' "$report" > /dev/null \
        || { jq . "$report"; echo "host archive ILP32 check failed" >&2; exit 1; }
    echo "host archive ILP32 (-m32) check passed"
fi
echo "host archive smoke test passed on a clean $base with: $packages"
