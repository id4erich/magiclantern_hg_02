#!/bin/bash
# Build the EOS M zip inside docker (run from Git Bash on Windows): bash docker/build-eosm.sh [clean]
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd -W 2>/dev/null || pwd)"
docker build -q -t ml-danne-build "$REPO/docker" > /dev/null
TARGET=zip
[ "$1" = "clean" ] && TARGET=clean
MSYS_NO_PATHCONV=1 docker run --rm -v "$REPO:/ml" -w /ml/platform/EOSM.202 ml-danne-build make -j16 $TARGET
# the build rewrites tracked tcc objects; don't let them show up as changes
git -C "$REPO" checkout -- tcc
