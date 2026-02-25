#!/bin/bash

# Download LibTorch (PyTorch C++ API) for macOS ARM64 (Apple Silicon)
# We will use PyTorch 2.2.2 which is stable and widely compatible.

LIBTORCH_URL="https://download.pytorch.org/libtorch/cpu/libtorch-macos-arm64-2.2.2.zip"
ZIP_NAME="libtorch.zip"
TARGET_DIR="libtorch"

if [ -d "$TARGET_DIR" ]; then
    echo "LibTorch is already downloaded and extracted at $TARGET_DIR"
    exit 0
fi

echo "Downloading LibTorch from $LIBTORCH_URL..."
curl -o $ZIP_NAME -L $LIBTORCH_URL

echo "Extracting..."
unzip -q $ZIP_NAME

echo "Cleaning up..."
rm $ZIP_NAME

echo "LibTorch successfully set up in $(pwd)/$TARGET_DIR"
