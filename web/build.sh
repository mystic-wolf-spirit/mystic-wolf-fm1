# SPDX-License-Identifier: MPL-2.0
# Builds mystic-wolf.wasm and packs the page into one file. FM1B: the fm1-base folder. CC: a clang with wasm32; LD: LLVM's lld as wasm-ld
set -e; cd "$(dirname "$0")"; FM1B=${FM1B:-../../../build-tools/fm1-base}; CC=${CC:-/opt/homebrew/opt/llvm/bin/clang}
LD=${LD:-/opt/homebrew/share/android-commandlinetools/build-tools/34.0.0/lld-bin/lld -flavor wasm}; T=$(mktemp -d)
F="--target=wasm32 -mcpu=mvp -mnontrapping-fptoint -mbulk-memory -O2 -ffast-math -fno-builtin -nostdlib -Wall -Wno-unused -DPLAT_HOST -DPLAT_WEB -I../app -I$FM1B/include -I. -I../app/build/gen"
$CC $F -c ../app/eng.c -o $T/engine.o; $CC $F -c ../app/scene.c -o $T/scene.o; $CC $F -c web.c -o $T/web.o
$LD --no-entry -z stack-size=65536 -o $T/big.wasm $T/engine.o $T/scene.o $T/web.o; python3 trimwasm.py $T/big.wasm mystic-wolf.wasm; ls -la mystic-wolf.wasm | awk '{print $5, $9}'
[ -f page.html ] && python3 pack.py || true
