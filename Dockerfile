# Cross-compiles SplashBox for the Smart Pro (aarch64). Ubuntu 20.04 keeps the required glibc old (2.31).
FROM ubuntu:20.04
ENV DEBIAN_FRONTEND=noninteractive
RUN dpkg --add-architecture arm64 \
 && sed -i 's/^deb /deb [arch=amd64] /' /etc/apt/sources.list \
 && printf 'deb [arch=arm64] http://ports.ubuntu.com/ubuntu-ports focal main universe\ndeb [arch=arm64] http://ports.ubuntu.com/ubuntu-ports focal-updates main universe\n' > /etc/apt/sources.list.d/arm64.list \
 && apt-get update \
 && apt-get install -y --no-install-recommends make zip gcc-aarch64-linux-gnu libsdl2-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
ENV SDL_CFLAGS="-I/usr/include/SDL2" SDL_LIBS="-L/usr/lib/aarch64-linux-gnu -lSDL2"
WORKDIR /src
