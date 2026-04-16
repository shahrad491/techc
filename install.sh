#!/bin/bash

set -e

echo "🚀 TechC Compiler Installation Script"
echo "======================================"
echo ""

# Check if running as root
if [ "$EUID" -eq 0 ]; then 
   echo "⚠️  Please do not run this script as root/sudo"
   echo "   The script will ask for sudo when needed"
   exit 1
fi

# Check for required tools
echo "📋 Checking dependencies..."

if ! command -v clang &> /dev/null; then
    echo "❌ clang not found. Please install clang first."
    exit 1
fi

if ! command -v make &> /dev/null; then
    echo "❌ make not found. Please install make first."
    exit 1
fi

if ! command -v python3 &> /dev/null; then
    echo "❌ python3 not found. Please install python3 first."
    exit 1
fi

echo "✅ All dependencies found"
echo ""

# Build the compiler
echo "🔨 Building TechC compiler..."
make clean
make

if [ ! -f "./techc" ]; then
    echo "❌ Build failed. techc binary not found."
    exit 1
fi

echo "✅ Build successful"
echo ""

# Install binary
echo "📦 Installing TechC..."
echo "   This requires sudo privileges"

sudo cp techc /usr/local/bin/techc
sudo chmod +x /usr/local/bin/techc

echo "✅ Binary installed to /usr/local/bin/techc"

# Install header file
echo "📚 Installing TechC header..."
sudo mkdir -p /usr/local/share/techc
sudo cp src/techc.h /usr/local/share/techc/techc.h

echo "✅ Header installed to /usr/local/share/techc/techc.h"

# Install LSP server
echo "🔧 Installing LSP server..."
sudo cp lsp/techc-lsp.py /usr/local/bin/techc-lsp.py
sudo chmod +x /usr/local/bin/techc-lsp.py

echo "✅ LSP server installed to /usr/local/bin/techc-lsp.py"
echo ""

# Verify installation
echo "🔍 Verifying installation..."
if command -v techc &> /dev/null; then
    echo "✅ TechC installed successfully!"
    echo ""
    techc --version
    echo ""
    echo "🎉 Installation complete!"
    echo ""
    echo "📖 Quick start:"
    echo "   techc init my-app"
    echo "   cd my-app"
    echo "   techc dev"
    echo ""
else
    echo "❌ Installation verification failed"
    exit 1
fi
