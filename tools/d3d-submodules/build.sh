#!/usr/bin/env bash
# Build and optionally install D7VK (ddraw), DXVK (d3d8/d3d9/d3d10core/d3d11/dxgi),
# and VKD3D-Proton (d3d12/d3d12core) for Kombucha using clang-cl + lld-link + Wine's PE libs.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRCDIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
BUILDDIR="$(pwd)"
ARCHS="x86_64 i386"
INSTALL_LIBDIR=""
STAMP_BUILTIN=1
BUILDTYPE="${D3D_BUILDTYPE:-release}"
JOBS="${D3D_JOBS:-$(nproc)}"

usage() {
    cat <<EOF
Usage: $0 [options]
  --srcdir <dir>          Wine/Kombucha source directory (default: $SRCDIR)
  --builddir <dir>        Out-of-tree Wine/Kombucha build directory (default: pwd)
  --archs "<list>"        Space- or comma-separated PE arches (default: "x86_64 i386")
  --install-libdir <dir>  Install staged DLLs into <dir>/wine/<arch>-windows/
  --no-stamp-builtin      Do not run winebuild --builtin on staged DLLs
  --buildtype <type>      Meson buildtype (default: release)
  -j <n>                  Parallel ninja jobs (default: nproc)
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --srcdir)         SRCDIR="$(cd "$2" && pwd)"; shift 2 ;;
        --builddir)       BUILDDIR="$(cd "$2" && pwd)"; shift 2 ;;
        --archs)          ARCHS="${2//,/ }"; shift 2 ;;
        --install-libdir) INSTALL_LIBDIR="$2"; shift 2 ;;
        --no-stamp-builtin) STAMP_BUILTIN=0; shift ;;
        --stamp-builtin)  STAMP_BUILTIN=1; shift ;;
        --buildtype)      BUILDTYPE="$2"; shift 2 ;;
        -j)               JOBS="$2"; shift 2 ;;
        -h|--help)        usage; exit 0 ;;
        *)                echo "Unknown option: $1" >&2; usage >&2; exit 1 ;;
    esac
done

# Locate meson
if [ -n "${MESON:-}" ]; then
    read -r -a MESON_CMD <<< "$MESON"
elif command -v meson >/dev/null 2>&1; then
    MESON_CMD=(meson)
elif [ -f "/home/jackie/Documents/GitHub/kombucha-proton-ge/meson/meson.py" ]; then
    MESON_CMD=(python3 /home/jackie/Documents/GitHub/kombucha-proton-ge/meson/meson.py)
else
    echo "ERROR: meson not found (set MESON=... or install meson)" >&2
    exit 1
fi

# Locate required host tools
for tool in clang-cl lld-link llvm-lib llvm-rc ninja; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "ERROR: required tool '$tool' not found in PATH" >&2
        exit 1
    fi
done

if command -v glslang >/dev/null 2>&1; then
    GLSLANG="$(command -v glslang)"
elif command -v glslangValidator >/dev/null 2>&1; then
    GLSLANG="$(command -v glslangValidator)"
else
    echo "ERROR: glslang or glslangValidator not found in PATH" >&2
    exit 1
fi

if [ -x "$BUILDDIR/tools/widl/widl" ]; then
    WIDL="$BUILDDIR/tools/widl/widl"
elif command -v widl >/dev/null 2>&1; then
    WIDL="$(command -v widl)"
else
    echo "ERROR: widl not found (build Wine tools first or install widl)" >&2
    exit 1
fi

WINEBUILD="$BUILDDIR/tools/winebuild/winebuild"
if [ "$STAMP_BUILTIN" -eq 1 ] && [ ! -x "$WINEBUILD" ]; then
    echo "ERROR: $WINEBUILD not found (build Wine tools first or pass --no-stamp-builtin)" >&2
    exit 1
fi

for sub in d7vk dxvk vkd3d-proton; do
    if [ ! -f "$SRCDIR/libs/$sub/meson.build" ]; then
        echo "ERROR: submodule libs/$sub is not initialized (run: git submodule update --init --recursive)" >&2
        exit 1
    fi
done

SHIM_INC="$SRCDIR/tools/d3d-submodules/shim-inc"
CRT_TABLES_SRC="$SRCDIR/tools/d3d-submodules/crt_tables.c"
WORKROOT="$BUILDDIR/d3d-submodules"
mkdir -p "$WORKROOT/bin"

# llvm-rc wrapper using Wine's headers (only overwrite on content change)
RC_WRAP="$WORKROOT/bin/rc-wine"
cat > "$RC_WRAP.tmp" <<EOF
#!/bin/sh
exec llvm-rc "/I$BUILDDIR/include" "/I$SRCDIR/include" "/I$SRCDIR/include/msvcrt" "\$@"
EOF
if [ ! -f "$RC_WRAP" ] || ! cmp -s "$RC_WRAP.tmp" "$RC_WRAP"; then
    mv -f "$RC_WRAP.tmp" "$RC_WRAP"
    chmod +x "$RC_WRAP"
else
    rm -f "$RC_WRAP.tmp"
fi

stage_dll() {
    local src="$1" dst="$2"
    mkdir -p "$(dirname "$dst")"
    cp -f "$src" "$dst"
    chmod 0755 "$dst"
    if [ "$STAMP_BUILTIN" -eq 1 ]; then
        "$WINEBUILD" --builtin "$dst"
    fi
}

build_arch() {
    local arch="$1"
    local target cpu_family cpu pe_dir
    case "$arch" in
        x86_64)
            target="x86_64-windows-msvc"
            cpu_family="x86_64"
            cpu="x86_64"
            pe_dir="x86_64-windows"
            ;;
        i386)
            target="i686-windows-msvc"
            cpu_family="x86"
            cpu="i686"
            pe_dir="i386-windows"
            ;;
        *)
            echo "Skipping unsupported PE arch: $arch" >&2
            return 0
            ;;
    esac

    echo "=== Building D7VK, DXVK, and VKD3D-Proton for $pe_dir ==="
    local archwork="$WORKROOT/work/$pe_dir"
    local libdir="$archwork/lib"
    local outdir="$WORKROOT/$pe_dir"
    mkdir -p "$libdir" "$outdir"

    # Populate <name>.lib symlinks from Wine's built PE import/static libraries
    for a in "$BUILDDIR"/dlls/*/"$pe_dir"/lib*.a "$BUILDDIR"/libs/*/"$pe_dir"/lib*.a; do
        [ -f "$a" ] || continue
        local base name
        base="$(basename "$a" .a)"
        name="${base#lib}"
        ln -sf "$a" "$libdir/${name}.lib"
        ln -sf "$a" "$libdir/${base}.a"
    done
    # PathCch* functions are exported by kernelbase.dll in Wine
    if [ -f "$BUILDDIR/dlls/kernelbase/$pe_dir/libkernelbase.a" ]; then
        ln -sf "$BUILDDIR/dlls/kernelbase/$pe_dir/libkernelbase.a" "$libdir/pathcch.lib"
    fi

    # Compile CRT section sentinels + TLS on-demand init + _DllMainCRTStartup wrapper
    local crt_obj="$archwork/crt_tables.obj"
    if [ ! -f "$crt_obj" ] || [ "$CRT_TABLES_SRC" -nt "$crt_obj" ]; then
        clang-cl --target="$target" -Wno-msvc-not-found /GS- /D_UCRT \
            -imsvc "$BUILDDIR/include" \
            -imsvc "$SRCDIR/include" \
            -imsvc "$SRCDIR/include/msvcrt" \
            /c "$CRT_TABLES_SRC" "/Fo:$crt_obj"
    fi

    # Write Meson cross-file (only overwrite on content change to avoid unnecessary reconfigures)
    local cross="$archwork/cross.txt"
    cat > "$cross.tmp" <<EOF
[binaries]
c = ['clang-cl', '-fuse-ld=lld', '--target=$target', '-Wno-msvc-not-found', '-Wno-microsoft-include', '-imsvc', '$SHIM_INC', '-imsvc', '$BUILDDIR/include', '-imsvc', '$SRCDIR/include', '-imsvc', '$SRCDIR/include/msvcrt']
cpp = ['clang-cl', '-fuse-ld=lld', '--target=$target', '-Wno-msvc-not-found', '-Wno-microsoft-include', '-imsvc', '$SHIM_INC', '-imsvc', '$BUILDDIR/include', '-imsvc', '$SRCDIR/include', '-imsvc', '$SRCDIR/include/msvcrt']
c_ld = 'lld-link'
cpp_ld = 'lld-link'
ar = 'llvm-lib'
rc = '$RC_WRAP'
windres = '$RC_WRAP'
widl = '$WIDL'
glslang = '$GLSLANG'

[built-in options]
c_args = ['/GS-', '/D_UCRT', '/DWIN32', '/D_WIN32', '-Wno-error=incompatible-pointer-types']
cpp_args = ['/GS-', '/D_UCRT', '/DWIN32', '/D_WIN32', '/FI$SHIM_INC/cxx_compat.h']
c_link_args = ['/NODEFAULTLIB', '/MERGE:.CRT=.rdata', '/LIBPATH:$libdir', '$crt_obj', 'c++.lib', 'compiler-rt.lib', 'winecrt0.lib', 'msvcp140.lib', 'vcruntime140.lib', 'ucrtbase.lib', 'kernel32.lib', 'user32.lib', 'gdi32.lib', 'advapi32.lib', 'ole32.lib', 'shell32.lib', 'shlwapi.lib', 'dxguid.lib', 'uuid.lib', 'ntdll.lib']
cpp_link_args = ['/NODEFAULTLIB', '/MERGE:.CRT=.rdata', '/LIBPATH:$libdir', '$crt_obj', 'c++.lib', 'compiler-rt.lib', 'winecrt0.lib', 'msvcp140.lib', 'vcruntime140.lib', 'ucrtbase.lib', 'kernel32.lib', 'user32.lib', 'gdi32.lib', 'advapi32.lib', 'ole32.lib', 'shell32.lib', 'shlwapi.lib', 'dxguid.lib', 'uuid.lib', 'ntdll.lib']

[properties]
needs_exe_wrapper = true

[host_machine]
system = 'windows'
cpu_family = '$cpu_family'
cpu = '$cpu'
endian = 'little'
EOF
    if [ ! -f "$cross" ] || ! cmp -s "$cross.tmp" "$cross"; then
        mv -f "$cross.tmp" "$cross"
    else
        rm -f "$cross.tmp"
    fi

    # 1. DXVK: d3d8.dll, d3d9.dll, d3d10core.dll, d3d11.dll, dxgi.dll
    local dxvk_bdir="$archwork/dxvk"
    if [ ! -f "$dxvk_bdir/build.ninja" ]; then
        "${MESON_CMD[@]}" setup \
            --cross-file "$cross" \
            --buildtype "$BUILDTYPE" \
            --force-fallback-for=libdisplay-info \
            "$dxvk_bdir" "$SRCDIR/libs/dxvk"
    fi
    ninja -C "$dxvk_bdir" -j "$JOBS"
    stage_dll "$dxvk_bdir/src/d3d8/d3d8.dll"          "$outdir/d3d8.dll"
    stage_dll "$dxvk_bdir/src/d3d9/d3d9.dll"          "$outdir/d3d9.dll"
    stage_dll "$dxvk_bdir/src/d3d10/d3d10core.dll"    "$outdir/d3d10core.dll"
    stage_dll "$dxvk_bdir/src/d3d11/d3d11.dll"        "$outdir/d3d11.dll"
    stage_dll "$dxvk_bdir/src/dxgi/dxgi.dll"          "$outdir/dxgi.dll"

    # 2. D7VK: ddraw.dll only (d3d9_static linked statically inside ddraw.dll; d3d9.dll comes from DXVK)
    #    D7VK proxies 2D/fallback DirectDraw calls to Wine's original ddraw.dll installed as ddraw_.dll.
    local d7vk_bdir="$archwork/d7vk"
    if [ ! -f "$d7vk_bdir/build.ninja" ]; then
        "${MESON_CMD[@]}" setup \
            --cross-file "$cross" \
            --buildtype "$BUILDTYPE" \
            --force-fallback-for=libdisplay-info \
            -Denable_dxgi=false -Denable_d3d8=false -Denable_d3d10=false -Denable_d3d11=false \
            "$d7vk_bdir" "$SRCDIR/libs/d7vk"
    fi
    ninja -C "$d7vk_bdir" -j "$JOBS" src/ddraw/ddraw.dll
    stage_dll "$d7vk_bdir/src/ddraw/ddraw.dll"        "$outdir/ddraw.dll"
    # Link Wine's original ddraw objects as ddraw_.dll (with PE export name "ddraw_.dll" so
    # Wine's builtin loader distinguishes it from D7VK's ddraw.dll without recursing).
    local wine_b_target
    case "$arch" in
        x86_64) wine_b_target="x86_64-windows" ;;
        i386)   wine_b_target="i686-windows" ;;
    esac
    if [ -x "$BUILDDIR/tools/winegcc/winegcc" ] && [ -f "$BUILDDIR/dlls/ddraw/$pe_dir/ddraw.o" ]; then
        local ddraw_res=()
        [ -f "$BUILDDIR/dlls/ddraw/version.res" ] && ddraw_res+=("$BUILDDIR/dlls/ddraw/version.res")
        [ -f "$BUILDDIR/dlls/ddraw/$pe_dir/ddraw_classes_r.res" ] && ddraw_res+=("$BUILDDIR/dlls/ddraw/$pe_dir/ddraw_classes_r.res")
        local wine_builtin_flag=()
        [ "$STAMP_BUILTIN" -eq 1 ] && wine_builtin_flag=(-Wl,--wine-builtin)
        cp -f "$SRCDIR/dlls/ddraw/ddraw.spec" "$archwork/ddraw_.spec"
        "$BUILDDIR/tools/winegcc/winegcc" -o "$outdir/ddraw_.dll" \
            --wine-objdir "$BUILDDIR" --cc-cmd="clang" -b "$wine_b_target" \
            "${wine_builtin_flag[@]}" -shared "$archwork/ddraw_.spec" \
            "$BUILDDIR/dlls/ddraw/$pe_dir"/*.o "${ddraw_res[@]}" \
            "$BUILDDIR/libs/dxguid/$pe_dir/libdxguid.a" \
            "$BUILDDIR/libs/uuid/$pe_dir/libuuid.a" \
            "$BUILDDIR/dlls/wined3d/$pe_dir/libwined3d.a" \
            "$BUILDDIR/dlls/user32/$pe_dir/libuser32.a" \
            "$BUILDDIR/dlls/gdi32/$pe_dir/libgdi32.a" \
            "$BUILDDIR/dlls/advapi32/$pe_dir/libadvapi32.a" \
            "$BUILDDIR/libs/winecrt0/$pe_dir/libwinecrt0.a" \
            "$BUILDDIR/libs/compiler-rt/$pe_dir/libcompiler-rt.a" \
            "$BUILDDIR/dlls/ucrtbase/$pe_dir/libucrtbase.a" \
            "$BUILDDIR/dlls/kernel32/$pe_dir/libkernel32.a" \
            "$BUILDDIR/dlls/ntdll/$pe_dir/libntdll.a" \
            --no-default-config -Wl,--build-id
    elif [ -f "$BUILDDIR/dlls/ddraw/$pe_dir/ddraw.dll" ]; then
        cp -f "$BUILDDIR/dlls/ddraw/$pe_dir/ddraw.dll" "$outdir/ddraw_.dll"
        chmod 0755 "$outdir/ddraw_.dll"
    fi

    # 3. VKD3D-Proton: d3d12.dll, d3d12core.dll
    local vkd3d_bdir="$archwork/vkd3d-proton"
    if [ ! -f "$vkd3d_bdir/build.ninja" ]; then
        "${MESON_CMD[@]}" setup \
            --cross-file "$cross" \
            --buildtype "$BUILDTYPE" \
            -Denable_extended_emulation=true \
            "$vkd3d_bdir" "$SRCDIR/libs/vkd3d-proton"
    fi
    ninja -C "$vkd3d_bdir" -j "$JOBS"
    stage_dll "$vkd3d_bdir/libs/d3d12/d3d12.dll"          "$outdir/d3d12.dll"
    stage_dll "$vkd3d_bdir/libs/d3d12core/d3d12core.dll"  "$outdir/d3d12core.dll"

    # Optionally install into <libdir>/wine/<pe_dir>/
    if [ -n "$INSTALL_LIBDIR" ]; then
        local dstdir="$INSTALL_LIBDIR/wine/$pe_dir"
        mkdir -p "$dstdir"
        for dll in ddraw.dll ddraw_.dll d3d8.dll d3d9.dll d3d10core.dll d3d11.dll dxgi.dll d3d12.dll d3d12core.dll; do
            if [ -f "$outdir/$dll" ]; then
                install -m 0755 "$outdir/$dll" "$dstdir/$dll"
            fi
        done
    fi
}

for arch in $ARCHS; do
    build_arch "$arch"
done

# Meson may create untracked subprojects/.wraplock files in source subtrees; keep submodules clean.
rm -f "$SRCDIR/libs/d7vk/subprojects/.wraplock" \
      "$SRCDIR/libs/dxvk/subprojects/.wraplock" \
      "$SRCDIR/libs/vkd3d-proton/subprojects/.wraplock"

echo "=== All D3D submodule DLLs built successfully ==="
for arch in $ARCHS; do
    case "$arch" in
        x86_64) pe_dir="x86_64-windows" ;;
        i386)   pe_dir="i386-windows" ;;
        *)      continue ;;
    esac
    ls -lh "$WORKROOT/$pe_dir"/*.dll
done
