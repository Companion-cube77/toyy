#!/bin/sh
# Builds SplashBox.zip for the Smart Pro using Docker (Linux, macOS, or Windows with WSL).
set -e
cd "$(dirname "$0")"
docker build -t splashbox-build .
docker run --rm -v "$PWD":/src splashbox-build make package
echo "Done: SplashBox.zip - unzip it onto the root of the SD card."
