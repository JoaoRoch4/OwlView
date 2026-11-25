#!/usr/bin/env bash
set -euo pipefail

sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  cmake \
  ninja-build \
  clang \
  clangd \
  lld \
  pkg-config \
  jq \
  ripgrep \
  openjdk-21-jdk-headless \
  nodejs \
  npm \
  python3-pip \
  unzip

python3 -m pip install --user --upgrade pip
npm install -g typescript
