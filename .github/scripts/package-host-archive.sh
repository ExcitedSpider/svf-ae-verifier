#!/usr/bin/env bash
# Package a built runtime image's verifier as a host archive, for running
# svf-verifier without a container engine.
#
# Usage: package-host-archive.sh <image> <platform> <label> <output directory>
#
# Writes svf-ae-verifier-<label>-<arch>.tar.gz. The archive
# holds one directory, svf/, laid out like the image's /opt/svf, so
# `tar -xzf <archive> -C /opt` installs it where svf-verifier looks for extapi.bc:
#
#   svf/bin/svf-verifier          svf/include/verifier.h
#   svf/lib/extapi.bc             svf/share/report.schema.json
#   svf/SVF_COMMIT, LLVM_VERSION, VERIFIER_COMMIT
#   svf/manifest.json             svf/share/licenses/
#
# manifest.json records the runtime the archive needs. `libraries` maps each
# shared library svf-verifier names (its ELF NEEDED entries) to the image
# package that provides it; packaging fails if one has no single owner or if
# LLVM, Clang or SVF is linked dynamically. `compile_packages` names what compiles
# the verifier's inputs: clang and llvm, and on amd64 libc6-dev-i386 for -m32.
# `packages` gives the image's version of all of these: the versions tested.
# Files are copied out of the image without running it, so any platform can be
# packaged, and the archive is reproducible from the same image.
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
# Stream the container's filesystem and keep only what the archive needs.
image_root="$stage/image"
mkdir -p "$image_root"
podman export "$container" | tar -xf - -C "$image_root" \
    opt/svf usr/local/bin/svf-verifier usr/local/include/verifier.h usr/local/share \
    var/lib/dpkg/status var/lib/dpkg/info usr/lib/os-release
root="$stage/svf"
mkdir -p "$root/bin" "$root/include" "$root/share"
cp -a "$image_root/opt/svf/." "$root/"
cp -a "$image_root/usr/local/bin/svf-verifier" "$root/bin/svf-verifier"
cp -a "$image_root/usr/local/include/verifier.h" "$root/include/verifier.h"
cp -a "$image_root/usr/local/share/svf-ae-verifier/report.schema.json" "$root/share/report.schema.json"
cp -a "$image_root/usr/local/share/licenses" "$root/share/licenses"
cp "$image_root/var/lib/dpkg/status" "$stage/dpkg-status"
cp -a "$image_root/var/lib/dpkg/info" "$stage/dpkg-info"
cp "$image_root/usr/lib/os-release" "$stage/os-release"

for file in bin/svf-verifier lib/extapi.bc include/verifier.h SVF_COMMIT LLVM_VERSION VERIFIER_COMMIT; do
    if [ ! -s "$root/$file" ]; then
        echo "image $image has no $file" >&2
        exit 1
    fi
done

llvm_version="$(cat "$root/LLVM_VERSION")"
llvm_major="${llvm_version%%.*}"

# The binary's shared libraries, from its dynamic section (no need to run it).
mapfile -t needed < <(readelf -d "$root/bin/svf-verifier" | sed -n 's/.*(NEEDED).*\[\(.*\)\]$/\1/p' | sort)
if [ "${#needed[@]}" -eq 0 ]; then
    echo "could not read the shared libraries of svf-verifier" >&2
    exit 1
fi
for library in "${needed[@]}"; do
    case "$library" in
        libLLVM*|libclang*|libSvf*|libSVF*)
            echo "svf-verifier links $library dynamically; the archive must not depend on it" >&2
            exit 1
            ;;
    esac
done
# Map each library to the image package that installed it.
case "$arch" in
    amd64) triplet=x86_64-linux-gnu ;;
    arm64) triplet=aarch64-linux-gnu ;;
    *) echo "unsupported platform $platform" >&2; exit 1 ;;
esac
libraries=""
for library in "${needed[@]}"; do
    owners="$( { grep -l -F -x -e "/usr/lib/$triplet/$library" -e "/lib/$triplet/$library" \
        "$stage"/dpkg-info/*.list || true; } | sed 's|.*/||; s|\.list$||; s|:.*||' | sort -u)"
    if [ "$(printf '%s\n' "$owners" | grep -c .)" -ne 1 ]; then
        echo "no single image package provides $library: ${owners:-none}" >&2
        exit 1
    fi
    libraries="$libraries$library $owners"$'\n'
done

# Print "<package> <version>" for an installed package; fail if it is not installed.
installed() {
    local result
    result="$(awk -v wanted="$1" '
        /^Package: / { package = $2 }
        /^Status: / { ok = ($0 == "Status: install ok installed") }
        /^Version: / { if (ok && package == wanted) print package, $2 }
    ' "$stage/dpkg-status")"
    if [ -z "$result" ]; then
        echo "image $image does not have $1 installed" >&2
        exit 1
    fi
    printf '%s\n' "$result"
}
# What compiles the verifier's inputs: the image's clang and llvm and, on amd64, the
# i386 libc headers that clang -m32 (ILP32 inputs) needs.
compile="clang-$llvm_major llvm-$llvm_major"
if [ "$arch" = amd64 ]; then
    compile="$compile libc6-dev-i386"
fi
# The libraries' packages and the compile packages, at the image's versions.
versions=""
while read -r package; do
    versions="$versions$(installed "$package")"$'\n'
done < <({ printf '%s' "$libraries" | cut -d' ' -f2; printf '%s\n' $compile; } | sort -u)
# shellcheck disable=SC1091
. "$stage/os-release"

jq -n \
    --arg label "$label" \
    --arg platform "$platform" \
    --arg verifier_commit "$(cat "$root/VERIFIER_COMMIT")" \
    --arg svf_commit "$(cat "$root/SVF_COMMIT")" \
    --arg llvm_version "$llvm_version" \
    --arg distribution "$ID $VERSION_CODENAME" \
    --arg libraries "$libraries" \
    --arg versions "$versions" \
    --arg compile "$compile" \
    'def pairs: split("\n") | map(select(length > 0) | split(" ") | {(.[0]): .[1]}) | add;
     {schema: 1, label: $label, platform: $platform, install_prefix: "/opt/svf",
      verifier_commit: $verifier_commit, svf_commit: $svf_commit, llvm_version: $llvm_version,
      runtime: {distribution: $distribution, libraries: ($libraries | pairs), packages: ($versions | pairs),
                compile_packages: ($compile | split(" "))}}' \
    > "$root/manifest.json"

mkdir -p "$output"
chmod -R u+rwX,go+rX,go-w "$root"
tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner --format=gnu \
    -C "$stage" -cf - svf | gzip -9n > "$output/$name"
echo "$output/$name"
