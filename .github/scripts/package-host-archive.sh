#!/usr/bin/env bash
# Package a built runtime image's verifier as a host archive, for running
# svf-verifier without a container engine.
#
# Usage: package-host-archive.sh <image> <platform> <label> <output directory>
#
# Writes svf-ae-verifier-<label>-<arch>.tar.gz and its .sha256 file. The archive
# holds one directory, svf/, laid out like the image's /opt/svf, so
# `tar -xzf <archive> -C /opt` installs it where svf-verifier looks for extapi.bc:
#
#   svf/bin/svf-verifier          svf/include/verifier.h
#   svf/lib/extapi.bc             svf/share/report.schema.json
#   svf/SVF_COMMIT, LLVM_VERSION, VERIFIER_COMMIT
#   svf/manifest.json             svf/share/licenses/
#
# svf-verifier links LLVM statically. It needs the image's distribution packages
# (libz3, libstdc++), and clang and opt of the same LLVM build to compile its
# inputs; manifest.json names their exact versions. Files are copied out of the
# image without running it, and the archive is byte-for-byte reproducible from
# the same image.
set -euo pipefail

image="$1"
platform="$2"
label="$3"
output="$4"
arch="${platform#linux/}"
name="svf-ae-verifier-$label-$arch.tar.gz"

stage="$(mktemp -d)"
container=""
cleanup() {
    rm -rf "$stage"
    if [ -n "$container" ]; then
        podman rm -f "$container" > /dev/null 2>&1 || true
    fi
}
trap cleanup EXIT

container="$(podman create --platform "$platform" "$image")"
root="$stage/svf"
mkdir -p "$root/bin" "$root/include" "$root/share/licenses"
podman cp "$container:/opt/svf/." "$root/"
podman cp "$container:/usr/local/bin/svf-verifier" "$root/bin/svf-verifier"
podman cp "$container:/usr/local/include/verifier.h" "$root/include/verifier.h"
podman cp "$container:/usr/local/share/svf-ae-verifier/report.schema.json" "$root/share/report.schema.json"
podman cp "$container:/usr/local/share/licenses/." "$root/share/licenses/"
podman cp "$container:/var/lib/dpkg/status" "$stage/dpkg-status"
podman cp "$container:/etc/os-release" "$stage/os-release"

for file in bin/svf-verifier lib/extapi.bc include/verifier.h SVF_COMMIT LLVM_VERSION VERIFIER_COMMIT; do
    if [ ! -s "$root/$file" ]; then
        echo "image $image has no $file" >&2
        exit 1
    fi
done

llvm_version="$(cat "$root/LLVM_VERSION")"
llvm_major="${llvm_version%%.*}"
# Print "<package> <version>" for each installed package that is named.
installed() {
    awk -v wanted=" $* " '
        /^Package: / { package = $2 }
        /^Status: / { ok = ($0 == "Status: install ok installed") }
        /^Version: / { if (ok && index(wanted, " " package " ")) print package, $2 }
    ' "$stage/dpkg-status"
}
packages=("clang-$llvm_major" "llvm-$llvm_major" libz3-4 libstdc++6)
versions="$(installed "${packages[@]}")"
for package in "${packages[@]}"; do
    if ! printf '%s\n' "$versions" | grep -q "^$package "; then
        echo "image $image does not have $package installed" >&2
        exit 1
    fi
done
# shellcheck disable=SC1091
. "$stage/os-release"

printf '%s\n' "$versions" | jq -R -s \
    --arg label "$label" \
    --arg platform "$platform" \
    --arg verifier_commit "$(cat "$root/VERIFIER_COMMIT")" \
    --arg svf_commit "$(cat "$root/SVF_COMMIT")" \
    --arg llvm_version "$llvm_version" \
    --arg distribution "$ID $VERSION_CODENAME" \
    '{schema: 1, label: $label, platform: $platform, install_prefix: "/opt/svf",
      verifier_commit: $verifier_commit, svf_commit: $svf_commit, llvm_version: $llvm_version,
      runtime: {distribution: $distribution,
                packages: (split("\n") | map(select(length > 0) | split(" ") | {(.[0]): .[1]}) | add)}}' \
    > "$root/manifest.json"

mkdir -p "$output"
chmod -R u+rwX,go+rX,go-w "$root"
tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner --format=gnu \
    -C "$stage" -cf - svf | gzip -9n > "$output/$name"
(cd "$output" && sha256sum "$name" > "$name.sha256")
echo "$output/$name"
