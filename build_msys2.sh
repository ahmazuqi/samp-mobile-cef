#!/bin/bash
export PATH=/mingw32/bin:$PATH

PLUGINDIR="/c/Users/Administrator/Documents/cef-mobile/samp-mobile-cef-plugin"
COMPDIR="/c/Users/Administrator/Documents/cef-mobile/liberaltown-framework/components"

cd "$PLUGINDIR"
rm -rf build_msys2
mkdir build_msys2

echo "[1/2] Configuring..."
cmake "$PLUGINDIR" \
    -B "$PLUGINDIR/build_msys2" \
    -G Ninja \
    -DCMAKE_CXX_COMPILER=g++ \
    -DCMAKE_C_COMPILER=gcc \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    2>&1

if [ $? -ne 0 ]; then echo "CONFIGURE FAILED"; exit 1; fi

echo "[2/2] Building..."
cmake --build "$PLUGINDIR/build_msys2" 2>&1

if [ $? -ne 0 ]; then echo "BUILD FAILED"; exit 1; fi

echo "Copying to components/..."
cp "$PLUGINDIR/build_msys2/samp-mobile-cef.dll" "$COMPDIR/samp-mobile-cef.dll" 2>/dev/null && echo "Copied DLL" || echo "No DLL found"
cp "$PLUGINDIR/build_msys2/samp-mobile-cef.so"  "$COMPDIR/samp-mobile-cef.so"  2>/dev/null && echo "Copied SO"  || echo "No SO found"

echo "DONE"
ls -la "$PLUGINDIR/build_msys2/samp-mobile-cef"* 2>/dev/null
