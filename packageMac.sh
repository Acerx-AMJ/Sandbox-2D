#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

rm -rf build Sandbox Sandbox_MacOS.zip

# Always build the dependencies from source so that they get linked statically
cmake -B build -DCMAKE_BUILD_TYPE=Release -DRELEASE_TYPE="Alpha" -DBUNDLE_DEPS=ON
cmake --build build --parallel

mkdir Sandbox
cp -r assets build/sandbox Sandbox/

# Fix for opening through Finder
printf '#!/bin/sh\ncd "$(dirname "$0")" && exec ./sandbox\n' > Sandbox/run.command
chmod +x Sandbox/run.command

zip -qr Sandbox_MacOS.zip Sandbox
rm -rf Sandbox
