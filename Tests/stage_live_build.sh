#!/bin/sh
# Builds the live room's look test (Tests/stage_live_shot.mm) into $TMPDIR/liveroom-tests. Run from the repo.
set -e
F=third_party/filament/v1.81.1/filament
mkdir -p "$TMPDIR/liveroom-tests"
clang++ -std=c++20 -O2 -fno-rtti -I Source -I $F/include Tests/stage_live_shot.mm Source/StageLive.mm -o "$TMPDIR/liveroom-tests/stage_live_shot" \
    -L $F/lib/arm64 $(cat Tests/stage_live_libs.txt) \
    -framework Foundation -framework AppKit -framework Metal -framework QuartzCore -framework CoreVideo -framework IOKit \
    -framework CoreGraphics -framework ImageIO -framework UniformTypeIdentifiers -framework OpenGL -framework IOSurface 2>&1 | grep -v "^ld: warning" || true

# the step that writes GPU-compressed copies of a model's pictures (macOS's own encoder; see the file's first lines)
clang -fobjc-arc -O2 Tests/stage_live_compress.m -o "$TMPDIR/liveroom-tests/stage_live_compress" \
    -framework Foundation -framework CoreGraphics -framework ImageIO
