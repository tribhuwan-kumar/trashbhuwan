#!/bin/sh

set -e
echo "Installing trashbhuwan..."

# Detect CPU architecture
RAW_ARCH=$(uname -m)
case "$RAW_ARCH" in
    x86_64|amd64)
        ARCH="x86_64"
        ;;
    aarch64|arm64)
        ARCH="arm64"
        ;;
    *)
        echo "Error: Unsupported architecture '$RAW_ARCH'."
        exit 1
        ;;
esac

ASSET_NAME="trashbhuwan-linux-${ARCH}.tar.gz"
RELEASE_DATA=$(curl -sL https://api.github.com/repos/tribhuwan-kumar/trashbhuwan/releases)
LATEST_RELEASE=$(echo "$RELEASE_DATA" | grep -oE '"tag_name":\s*"[^"]+"' | head -n 1 | cut -d'"' -f4)

if [ -z "$LATEST_RELEASE" ]; then
    echo "Error: No releases found."
    exit 1
fi

echo "Latest version: $LATEST_RELEASE ($ARCH)"
ASSET_URL=$(echo "$RELEASE_DATA" | grep -oE '"browser_download_url":\s*"[^"]+"' | cut -d'"' -f4 | grep "/${ASSET_NAME}$" | head -n 1)

if [ -z "$ASSET_URL" ]; then
    echo "Error: No Linux ($ARCH) release asset ($ASSET_NAME) found for version $LATEST_RELEASE."
    exit 1
fi

echo "Downloading asset from: $ASSET_URL"

# Set up directories
BIN_DIR="/usr/local/bin"
TMP_DIR=$(mktemp -d)
TAR_FILE="$TMP_DIR/$ASSET_NAME"

# Use sudo if /usr/local/bin is not writable by current user
SUDO=""
if [ ! -w "$BIN_DIR" ] && [ "$(id -u)" -ne 0 ]; then
    SUDO="sudo"
fi

if [ ! -d "$BIN_DIR" ]; then
    $SUDO mkdir -p "$BIN_DIR"
fi

if [ -f "/usr/local/bin/trashbhuwan" ]; then
    # delete already existing
    $SUDO rm "/usr/local/bin/trashbhuwan" > /dev/null 2>&1
fi

# Download and extract the asset
curl -sL "$ASSET_URL" -o "$TAR_FILE"
$SUDO tar -xzf "$TAR_FILE" -C "$BIN_DIR"
$SUDO chmod +x "$BIN_DIR/trashbhuwan"

# Clean up
rm -rf "$TMP_DIR"

# Verify installation
if [ ! -x "$BIN_DIR/trashbhuwan" ]; then
    echo "Error: trashbhuwan binary is not executable."
    exit 1
fi

# Add `/usr/local/bin` to PATH if not already present
if ! echo "$PATH" | grep -q "$BIN_DIR"; then
    SHELL_CONFIG=""
    case "$SHELL" in
        */zsh)
            SHELL_CONFIG="$HOME/.zshrc"
            ;;
        */bash)
            SHELL_CONFIG="$HOME/.bashrc"
            ;;
    esac

    if [ -n "$SHELL_CONFIG" ]; then
        echo 'export PATH="/usr/local/bin:$PATH"' >> "$SHELL_CONFIG"
        echo "Added '/usr/local/bin' to PATH in $SHELL_CONFIG. Please restart your terminal or run: source $SHELL_CONFIG"
    else
        echo "Please add '/usr/local/bin' to your PATH manually."
    fi
fi

echo "Trashbhuwan installed successfully!!"
echo "To get started, run: trashbhuwan"

