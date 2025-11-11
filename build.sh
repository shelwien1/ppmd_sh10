#!/bin/bash
set -e

echo "Building PPMd compressor..."
g++ -o pmd.exe pmd.cpp -O3
echo "Build complete: pmd.exe"
