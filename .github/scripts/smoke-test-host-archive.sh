#!/usr/bin/env bash
# Smoke-test a host archive: in the runtime image with its own verifier files
# removed, install the archive into /opt and verify a small C program with it.
# This checks the archive is complete given the packages its manifest names.
#
# Usage: smoke-test-host-archive.sh <image> <platform> <archive>
set -euo pipefail

image="$1"
platform="$2"
archive="$(cd "$(dirname "$3")" && pwd)/$(basename "$3")"

(cd "$(dirname "$archive")" && sha256sum -c "$(basename "$archive").sha256")

report="$(mktemp)"
trap 'rm -f "$report"' EXIT

podman run --rm --platform "$platform" --network none \
    -v "$archive:/archive.tar.gz:ro" "$image" sh -ec '
rm -rf /opt/svf /usr/local/bin/svf-verifier /usr/local/include/verifier.h
tar -xzf /archive.tar.gz -C /opt
test "$(ls /opt)" = svf
PATH=/opt/svf/bin:$PATH
cat > t.c <<EOF
#include <verifier.h>
int main(void)
{
    int x = 1;
    verifier_assert(x == 1);
    int a[4];
    a[2] = x;
    return a[2];
}
EOF
clang -I/opt/svf/include -g -S -emit-llvm -Xclang -disable-O0-optnone -fno-discard-value-names t.c -o t.raw.ll
opt -S -p=mem2reg t.raw.ll -o t.ll
svf-verifier -property=reach,overflow t.ll
' > "$report"

jq -e --slurpfile manifest <(tar -xzOf "$archive" svf/manifest.json) '
    .status == "ok"
    and .properties.reach == "proved"
    and (.sites | length) > 0
    and .svf_commit == $manifest[0].svf_commit
    and .llvm_version == $manifest[0].llvm_version
' "$report" > /dev/null || { jq . "$report"; echo "host archive check failed" >&2; exit 1; }
echo "host archive smoke test passed: $archive"
