#!/usr/bin/env bash

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

export ARCH=arm64

JOBS="${JOBS:-$(nproc)}"
TOOLCHAINS_DIR="${TOOLCHAINS_DIR:-$ROOT/../toolchains}"
CLANG_VERSION="${CLANG_VERSION:-clang-r614150}"

if [ -z "${CLANG_DIR:-}" ]; then
	CLANG_DIR="$TOOLCHAINS_DIR/clang/host/linux-x86/$CLANG_VERSION"
	if [ ! -x "$CLANG_DIR/bin/clang" ]; then
		if [ -x "$TOOLCHAINS_DIR/fetch-clang.sh" ]; then
			echo "Downloading $CLANG_VERSION from the toolchains repository..."
			"$TOOLCHAINS_DIR/fetch-clang.sh" "$CLANG_VERSION"
		elif command -v clang >/dev/null 2>&1 && command -v ld.lld >/dev/null 2>&1; then
			# Fallback to system LLVM toolchain when the prebuilt toolchains repo is unavailable.
			CLANG_DIR=""
		else
			echo "ERROR: toolchain not found at $CLANG_DIR" >&2
			echo "Opções:" >&2
			echo "  1) Clone https://github.com/SaneHyuke/toolchains.git em $TOOLCHAINS_DIR" >&2
			echo "  2) Defina CLANG_DIR=/caminho/para/clang (deve conter bin/clang)" >&2
			echo "  3) Instale clang/lld/llvm no sistema (clang e ld.lld no PATH)" >&2
			exit 1
		fi
	fi
fi

if [ -n "$CLANG_DIR" ]; then
	if [ ! -x "$CLANG_DIR/bin/clang" ]; then
		echo "ERROR: clang not found at $CLANG_DIR/bin/clang" >&2
		exit 1
	fi
	export PATH="$CLANG_DIR/bin:$PATH"
	echo "Using toolchain: $CLANG_DIR"
else
	echo "Using system LLVM toolchain: $(command -v clang)"
fi

for tool in clang ld.lld llvm-ar llvm-nm make depmod tar gzip; do
	command -v "$tool" >/dev/null || {
		echo "ERROR: $tool is required" >&2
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
# Build original A12s DTBOs (best-effort; do not fail the whole build if dtbo-only issues occur)
make "${MAKE_FLAGS[@]}" -j"$JOBS" samsung/a12s/a12s_eur_open_w00_r00.dtbo samsung/a12s/a12s_eur_open_w00_r01.dtbo || echo "WARN: DTBO build failed (continuing)"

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
	"$ROOT/tools/pack_anykernel.sh" 		--kernel "$ROOT/arch/arm64/boot/Image.gz" 		--dtb "$ROOT/arch/arm64/boot/dts/exynos/exynos850-a12s.dtb" 		--out "$AK_OUT_DIR"
else
	echo "WARN: 'zip' not found; skipping AnyKernel3 zip/tar packaging." >&2
	echo "Install zip and run: tools/pack_anykernel.sh --out $AK_OUT_DIR" >&2
fi

echo "Build complete:"
ls -lh "${ARTIFACTS[@]}" "${DTBO_ARTIFACTS[@]}" "$AK_OUT_DIR"/RiggsDosson-A12s-AnyKernel3.zip "$AK_OUT_DIR"/RiggsDosson-A12s-AnyKernel3.tar.gz 2>/dev/null || true
