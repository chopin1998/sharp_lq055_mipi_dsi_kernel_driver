#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
sdk=${K:-"$HOME/Build/rk3576_kernel"}
kernel=${KERNEL_SRC:-"$sdk/linux"}
out=${KERNEL_OUT:-"$sdk/out/kernel"}
prefix=${CROSS_COMPILE:-"$sdk/toolchain/bin/aarch64-none-linux-gnu-"}
mkdir -p build
stage=$(mktemp -d "$PWD/build/kbuild.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
mkdir -p "$stage/arch/arm64" "$stage/module"
cp -a "$out"/{include,scripts,.config,Module.symvers} "$stage/"
cp -a "$out/arch/arm64/include" "$stage/arch/arm64/"
cp Makefile panel-sharp-lq055.c "$stage/module/"
make -s -C "$kernel" O="$stage" M="$stage/module" ARCH=arm64 CROSS_COMPILE="$prefix" modules
mv "$stage/module/panel-sharp-lq055.ko" build/
echo "Built build/panel-sharp-lq055.ko for $(cat "$out/include/config/kernel.release")"
