#!/usr/bin/env bash

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

export ARCH=arm64
export LLVM=1
export LLVM_IAS=1
export DTC_FLAGS="-@"
export KBUILD_BUILD_USER="IKARIOS"
export KBUILD_BUILD_HOST="github-actions"

JOBS="${JOBS:-$(nproc)}"
TOOLCHAINS_DIR="${TOOLCHAINS_DIR:-$ROOT/../toolchains}"
CLANG_VERSION="${CLANG_VERSION:-clang-r614150}"

# Resolve clang toolchain directory.
# Order:
# 1) CLANG_DIR env var (set by user/CI)
# 2) $TOOLCHAINS_DIR/clang/host/linux-x86/<version> (AOSP prebuilt layout)
# 3) $TOOLCHAINS_DIR/clang-<version>/bin/clang (flat AOSP tarball layout)
# 4) clang/ld.lld on PATH (system or previously downloaded toolchain)
resolve_clang_dir() {
    if [ -n "${CLANG_DIR:-}" ] && [ -x "${CLANG_DIR}/bin/clang" ]; then
        echo "$CLANG_DIR"
        return 0
    fi

    local candidates=(
        "$TOOLCHAINS_DIR/clang/host/linux-x86/$CLANG_VERSION"
        "$TOOLCHAINS_DIR/clang-*/$CLANG_VERSION"
        "$TOOLCHAINS_DIR/clang-*"
        "$HOME/clang"
    )
    for c in "${candidates[@]}"; do
        # expand globs
        for d in $c; do
            if [ -x "$d/bin/clang" ]; then
                echo "$d"
                return 0
            fi
        done
    done

    # clang on PATH without a specific dir
    if command -v clang >/dev/null 2>&1 && command -v ld.lld >/dev/null 2>&1; then
        echo ""
        return 0
    fi

    return 1
}

CLANG_DIR="$(resolve_clang_dir || true)"

if [ -z "$CLANG_DIR" ]; then
    echo "ERROR: clang toolchain not found" >&2
    echo "Opções:" >&2
    echo "  1) Defina CLANG_DIR=/caminho/para/clang (deve conter bin/clang)" >&2
    echo "  2) Clone https://github.com/SaneHyuke/toolchains.git em $TOOLCHAINS_DIR" >&2
    echo "  3) Instale clang/lld/llvm no sistema (clang e ld.lld no PATH)" >&2
    exit 1
fi

if [ -n "$CLANG_DIR" ]; then
    export PATH="$CLANG_DIR/bin:$PATH"
    echo "Using toolchain: $CLANG_DIR"
else
    echo "Using system/PATH LLVM toolchain: $(command -v clang)"
fi

for tool in clang ld.lld llvm-ar llvm-nm make depmod tar gzip; do
    command -v "$tool" >/dev/null || {
        echo "ERROR: $tool is required (not found in PATH)" >&2
        exit 1
    }
done

OUT_DIR="$ROOT/out/a12s"
MODULES_INSTALL_DIR="$OUT_DIR/modules"
MODULES_ARCHIVE="$OUT_DIR/a12s-modules.tar.gz"

MAKE_FLAGS=(
    ARCH=arm64
    LLVM=1
)

mkdir -p "$OUT_DIR"
make "${MAKE_FLAGS[@]}" exynos850_a12s_defconfig
make "${MAKE_FLAGS[@]}" -j"$JOBS" Image.gz exynos/exynos850-a12s.dtb modules
# Build original A12s DTBOs (kbuild target, fallback to dtc directly)
if ! make "${MAKE_FLAGS[@]}" -j"$JOBS" samsung/a12s/a12s_eur_open_w00_r00.dtbo samsung/a12s/a12s_eur_open_w00_r01.dtbo 2>/dev/null; then
    echo "WARN: kbuild DTBO target failed, falling back to dtc directly" >&2
    dtc ${DTC_FLAGS} -I dts -O dtb -o arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r00.dtbo arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r00.dtso
    dtc ${DTC_FLAGS} -I dts -O dtb -o arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r01.dtbo arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r01.dtso
fi

KERNELRELEASE="$(make "${MAKE_FLAGS[@]}" -s kernelrelease)"
make "${MAKE_FLAGS[@]}" INSTALL_MOD_PATH="$MODULES_INSTALL_DIR" modules_install

tar --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" \
    --owner=0 --group=0 --numeric-owner \
    --exclude="$MODULES_INSTALL_DIR/lib/modules/$KERNELRELEASE/build" \
    --exclude="$MODULES_INSTALL_DIR/lib/modules/$KERNELRELEASE/source" \
    --transform="s|^/*${MODULES_INSTALL_DIR#/}/lib/||" \
    -cf - "$MODULES_INSTALL_DIR/lib/modules/$KERNELRELEASE" \
    | gzip -n > "$MODULES_ARCHIVE"

ARTIFACTS=(
    arch/arm64/boot/Image.gz
    arch/arm64/boot/dts/exynos/exynos850-a12s.dtb
    "$MODULES_ARCHIVE"
)

DTBO_ARTIFACTS=(
    arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r00.dtbo
    arch/arm64/boot/dts/samsung/a12s/a12s_eur_open_w00_r01.dtbo
)

for artifact in "${ARTIFACTS[@]}"; do
    test -s "$artifact" || {
        echo "ERROR: missing build artifact: $artifact" >&2
        exit 1
    }
done

# Package AnyKernel3 (zip + tar.gz)
AK_OUT_DIR="$OUT_DIR"
if command -v zip >/dev/null 2>&1; then
    "$ROOT/tools/pack_anykernel.sh" --kernel "$ROOT/arch/arm64/boot/Image.gz" --dtb "$ROOT/arch/arm64/boot/dts/exynos/exynos850-a12s.dtb" --out "$AK_OUT_DIR"
else
    echo "WARN: 'zip' not found; skipping AnyKernel3 zip/tar packaging." >&2
    echo "Install zip and run: tools/pack_anykernel.sh --out $AK_OUT_DIR" >&2
fi

echo "Build complete:"
ls -lh "${ARTIFACTS[@]}" "${DTBO_ARTIFACTS[@]}" "$AK_OUT_DIR"/IKARIOS-A12s-AnyKernel3.zip "$AK_OUT_DIR"/IKARIOS-A12s-AnyKernel3.tar.gz 2>/dev/null || true
