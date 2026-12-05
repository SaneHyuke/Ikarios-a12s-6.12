#!/usr/bin/env bash
set -Eeuo pipefail

# Creates an AnyKernel3 flashable package (zip and tar.gz) for A12s (SM-A127F).
#
# Usage:
#   tools/pack_anykernel.sh [--kernel arch/arm64/boot/Image.gz] [--dtb arch/arm64/boot/dts/exynos/exynos850-a127f.dtb] [--out out/a12s]

OUT_DIR="out/a12s"
KERNEL_IMAGE=""
DTB_IMAGE=""

while (($# > 0)); do
  case "$1" in
    --kernel) KERNEL_IMAGE="$2"; shift 2 ;;
    --dtb) DTB_IMAGE="$2"; shift 2 ;;
    --out) OUT_DIR="$2"; shift 2 ;;
    -h|--help)
      echo "Uso: tools/pack_anykernel.sh [--kernel arch/arm64/boot/Image.gz] [--dtb arch/arm64/boot/dts/exynos/exynos850-a127f.dtb] [--out out/a12s]"
      exit 0
      ;;
    *) echo "Argumento desconhecido: $1" >&2; exit 2 ;;
  esac
done

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
AK_DIR="$ROOT_DIR/anykernel"

if [[ -z "$KERNEL_IMAGE" ]]; then
  KERNEL_IMAGE="$ROOT_DIR/arch/arm64/boot/Image.gz"
fi
if [[ -z "$DTB_IMAGE" ]]; then
  DTB_IMAGE="$ROOT_DIR/arch/arm64/boot/dts/exynos/exynos850-a127f.dtb"
fi

if [[ ! -d "$AK_DIR" ]]; then
  echo "Erro: diretório AnyKernel não encontrado: $AK_DIR" >&2
  exit 1
fi
if [[ ! -f "$KERNEL_IMAGE" ]]; then
  echo "Erro: imagem do kernel não encontrada: $KERNEL_IMAGE" >&2
  echo "Dica: compile com ./build_kernel.sh ou passe --kernel" >&2
  exit 1
fi

mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
NAME="RiggsDosson-A12s-AnyKernel3"
ZIP_NAME="${NAME}.zip"
TAR_NAME="${NAME}.tar.gz"

TMP_DIR="$(mktemp -d "${OUT_DIR}/anykernel.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT

cp -a "$AK_DIR/." "$TMP_DIR/"
cp -f "$KERNEL_IMAGE" "$TMP_DIR/$(basename "$KERNEL_IMAGE")"
# Also provide Image.gz name expected by anykernel.sh
if [[ "$(basename "$KERNEL_IMAGE")" != "Image.gz" && "$(basename "$KERNEL_IMAGE")" != "Image" ]]; then
  cp -f "$KERNEL_IMAGE" "$TMP_DIR/Image.gz"
fi

if [[ -f "$DTB_IMAGE" ]]; then
  mkdir -p "$TMP_DIR/dtb"
  cp -f "$DTB_IMAGE" "$TMP_DIR/dtb/$(basename "$DTB_IMAGE")"
  cp -f "$DTB_IMAGE" "$TMP_DIR/$(basename "$DTB_IMAGE")"
  echo "DTB incluído: $(basename "$DTB_IMAGE")"
else
  echo "Aviso: DTB não encontrado ($DTB_IMAGE), pacote será gerado sem DTB." >&2
fi

# Clean previous outputs
rm -f "$OUT_DIR/$ZIP_NAME" "$OUT_DIR/$TAR_NAME"

# Create zip
(
  cd "$TMP_DIR"
  zip -r9 "$OUT_DIR/$ZIP_NAME" . -x '*.git*'
)

# Create tar.gz
tar -C "$TMP_DIR" --exclude='.git*' -czf "$OUT_DIR/$TAR_NAME" .

echo "AnyKernel3 zip criado: $OUT_DIR/$ZIP_NAME"
echo "AnyKernel3 tar criado: $OUT_DIR/$TAR_NAME"
ls -lh "$OUT_DIR/$ZIP_NAME" "$OUT_DIR/$TAR_NAME"
