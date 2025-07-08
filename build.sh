#!/bin/bash

# Exit on error
set -e

# Create build directory if it doesn't exist
mkdir -p build

# Navigate to build directory
cd build

# Configure with CMake
echo "Configuring project with CMake..."
cmake ..

# Build the project
echo "Building project..."
make -j$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)

# Check if build was successful
if [ $? -eq 0 ]; then
    echo "Build successful!"
    echo "Binary location: $(pwd)/file_transfer"
    echo ""
    echo "Usage:"
    echo "  Server mode: ./file_transfer --server [options]"
    echo "  Client mode: ./file_transfer --client [options]"
else
    echo "Build failed!"
    exit 1
fi

# Return to original directory
cd ..