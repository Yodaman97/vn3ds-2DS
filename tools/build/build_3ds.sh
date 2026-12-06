#!/bin/sh
# Run inside the pinned image, or with its /opt/devkitpro tree extracted.
set -eu
cd "$(dirname "$0")/../.."
VERSION=${VERSION:-v0.3.3-test}
case "$VERSION" in
    dev|v0.3.3|v0.3.3-test) ;;
    *) echo "This checkpoint builds only approved milestones through v0.3.3" >&2; exit 1 ;;
esac
: "${DEVKITPRO:?Set DEVKITPRO to the pinned devkitPro directory}"
export DEVKITPRO="$(cd "$DEVKITPRO" && pwd -P)"
export DEVKITARM="$(cd "${DEVKITARM:-$DEVKITPRO/devkitARM}" && pwd -P)"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
export LC_ALL=C TZ=UTC
export SOURCE_DATE_EPOCH="$(git show -s --format=%ct HEAD)"
mkdir -p build/artifacts
# Clean rebuilds avoid stale objects when VERSION or compiler flags change.
make -C engine clean
make -C engine -j"${JOBS:-2}" VERSION="$VERSION"
cp engine/vn3ds.3dsx build/artifacts/vn3ds.3dsx
cp engine/vn3ds.elf engine/vn3ds.smdh build/artifacts/
if [ "${VERIFY_REPRODUCIBLE:-1}" = 1 ]; then
    make -C engine clean
    make -C engine -j"${JOBS:-2}" VERSION="$VERSION"
    cmp build/artifacts/vn3ds.3dsx engine/vn3ds.3dsx
    cmp build/artifacts/vn3ds.elf engine/vn3ds.elf
    cmp build/artifacts/vn3ds.smdh engine/vn3ds.smdh
    echo "PASS: two clean builds produced identical 3DSX, ELF and SMDH"
fi
. tools/build/toolchain.env
{
    printf 'project=VN3DS-2DS\nversion=%s\ncommit=%s\n' "$VERSION" "$(git rev-parse HEAD)"
    printf 'working_tree_dirty=%s\n' "$(test -z "$(git status --porcelain --untracked-files=normal)" && echo false || echo true)"
    printf 'toolchain_image=%s\nsource_date_epoch=%s\n' "$VN3DS_BUILD_IMAGE" "$SOURCE_DATE_EPOCH"
    printf 'self_updates=fork-only-manual-install\nminimum_hardware=original Nintendo 2DS\nhardware_tested=false\n'
    printf 'repeat_build_compared=%s\n' "${VERIFY_REPRODUCIBLE:-1}"
    arm-none-eabi-gcc --version | head -1
    make --version | head -1
    # Include exact package identities from the pinned image's package DB.
    for desc in "$DEVKITPRO"/pacman/var/lib/pacman/local/*/desc; do
        [ -f "$desc" ] || continue
        awk '/^%NAME%$/{getline; n=$0} /^%VERSION%$/{getline; print n "=" $0}' "$desc"
    done | sort
} > build/artifacts/build-info.txt
(cd build/artifacts && sha256sum vn3ds.3dsx vn3ds.elf vn3ds.smdh > SHA256SUMS)
echo "Build artifacts: build/artifacts"
