#!/bin/bash
set -e

sudo apt install -y build-essential tar git zip unzip curl pkg-config cmake

if [ ! -d "./vcpkg" ]; then
  git clone https://github.com/microsoft/vcpkg.git
fi

cd vcpkg
./bootstrap-vcpkg.sh
cd ..
./vcpkg/vcpkg install
