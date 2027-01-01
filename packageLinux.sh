#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

rm -rf build Sandbox Sandbox_Linux_x86_64.tar.gz

# Always build the dependencies from source so that they get linked statically
cmake -B build -DCMAKE_BUILD_TYPE=Release -DRELEASE_TYPE="Alpha" -DSTATIC_RUNTIME=ON -DBUNDLE_DEPS=ON
cmake --build build --parallel

mkdir Sandbox
cp -r assets build/sandbox Sandbox/

# The game loads assets relative to the working directory
printf '#!/bin/sh\ncd "$(dirname "$0")" && exec ./sandbox\n' > Sandbox/run.sh
chmod +x Sandbox/run.sh

tar -czf Sandbox_Linux_x86_64.tar.gz Sandbox
rm -rf Sandbox
