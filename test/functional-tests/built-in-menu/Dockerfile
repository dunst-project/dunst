ARG BASE_IMAGE=ubuntu:24.04
FROM ${BASE_IMAGE}

ARG APT_MIRROR=http://archive.ubuntu.com/ubuntu
ARG APT_SECURITY_MIRROR=http://security.ubuntu.com/ubuntu

ENV DEBIAN_FRONTEND=noninteractive

RUN if [ -f /etc/apt/sources.list.d/ubuntu.sources ]; then \
        sed -i \
            -e "s|http://archive.ubuntu.com/ubuntu|${APT_MIRROR}|g" \
            -e "s|http://security.ubuntu.com/ubuntu|${APT_SECURITY_MIRROR}|g" \
            /etc/apt/sources.list.d/ubuntu.sources; \
    fi && \
    apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    pkg-config \
    meson \
    ninja-build \
    valgrind \
    python3 \
    libcairo2-dev \
    libglib2.0-dev \
    libgdk-pixbuf-2.0-dev \
    libpango1.0-dev \
    libwayland-dev \
    libwayland-bin \
    wayland-protocols \
    libxkbcommon-dev \
    libnotify-dev \
    libx11-dev \
    libxext-dev \
    libxinerama-dev \
    libxrandr-dev \
    libxss-dev \
    dbus \
    procps \
    xvfb \
    xdotool \
    imagemagick \
    fonts-dejavu-core \
    fonts-wqy-zenhei \
    sway \
    wtype \
    wlrctl \
    grim \
    wayland-utils \
    && rm -rf /var/lib/apt/lists/*
