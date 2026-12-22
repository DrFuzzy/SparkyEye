#!/usr/bin/env bash
# -----------------------------------------------------------------------------
# build_overlay.sh - build the KR260 B512 DPU overlay (dpu.bit/.hwh/.xclbin)
#
# Flow (mirrors Xilinx/DPU-PYNQ boards/Makefile):
#   1. Vivado : hardware/vivado/create_platform.tcl  -> extensible platform XSA
#   2. Vivado : package DPUCZDX8G and sfm_xrt_top RTL kernels -> .xo
#   3. Vitis  : v++ --link the kernels into the platform      -> dpu.xclbin/.bit
#   4. Copy dpu.bit, dpu.hwh, dpu.xclbin and arch.json to hardware/build/overlay
#
# Requirements:
#   * Vivado + Vitis sourced (settings64.sh). The DPU IP v4.1 (Vitis AI 3.5)
#     is officially validated with 2023.1; newer tools usually work but are
#     unsupported, so use 2023.1 if you hit IP packaging errors.
#   * DPU TRD sources, DPUCZDX8G_VAI_v3.5.tar.gz. Either set DPU_TRD_DIR to
#     the extracted folder (the one containing dpu_ip/ and prj/), extract it
#     anywhere under hardware/build/, or let this script try to download it.
#
# Usage:
#   source /opt/Xilinx/2025.2/Vitis/settings64.sh
#   DPU_TRD_DIR=/path/to/DPUCZDX8G_VAI_v3.5 hardware/vitis/build_overlay.sh
# -----------------------------------------------------------------------------
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
build="$repo/hardware/build"
prj="$build/vitis"
out="$build/overlay"
xsa="$build/vivado/kr260_dpu_platform.xsa"
board="kr260_som"
target="hw"

command -v vivado >/dev/null || { echo "ERROR: source Vivado/Vitis settings64.sh first" >&2; exit 1; }
command -v v++    >/dev/null || { echo "ERROR: v++ not found; source Vitis settings64.sh" >&2; exit 1; }

mkdir -p "$build/logs" "$prj" "$out"

# 1. Platform ----------------------------------------------------------------
if [[ ! -f "$xsa" ]]; then
    echo ">> Creating Vivado platform"
    (cd "$build/logs" && vivado -mode batch -nojournal -notrace \
        -source "$repo/hardware/vivado/create_platform.tcl" | tee create_platform.log)
fi

# 2. DPU TRD sources ---------------------------------------------------------
trd="${DPU_TRD_DIR:-}"
if [[ -z "$trd" ]]; then
    # look for a previously extracted TRD in hardware/build
    trd="$(dirname "$(find "$build" -maxdepth 3 -type d -name dpu_ip -path '*DPUCZDX8G*' 2>/dev/null | head -n1)" 2>/dev/null || true)"
fi
if [[ -z "$trd" || ! -d "$trd/dpu_ip" ]]; then
    echo ">> Downloading DPU TRD (Vitis AI 3.5) to $build"
    archive="$build/DPUCZDX8G_VAI_v3.5.tar.gz"
    wget -O "$archive" "https://www.xilinx.com/bin/public/openDownload?filename=DPUCZDX8G_VAI_v3.5.tar.gz" || true
    if ! tar -tzf "$archive" >/dev/null 2>&1; then
        rm -f "$archive"
        echo "ERROR: automatic download failed. Download DPUCZDX8G_VAI_v3.5.tar.gz in a browser" >&2
        echo "       (see README.md, 'Rebuilding the hardware'), extract it and set DPU_TRD_DIR." >&2
        exit 1
    fi
    tar -xzf "$archive" -C "$build" && rm -f "$archive"
    trd="$(dirname "$(find "$build" -maxdepth 3 -type d -name dpu_ip -path '*DPUCZDX8G*' | head -n1)")"
fi
[[ -d "$trd/dpu_ip" && -d "$trd/prj/Vitis" ]] || {
    echo "ERROR: $trd does not look like a DPUCZDX8G TRD (missing dpu_ip/ or prj/Vitis/)" >&2; exit 1; }
trd="$(cd "$trd" && pwd)"

# 3. Kernel packaging project -------------------------------------------------
echo ">> Preparing kernel packaging in $prj"
mkdir -p "$prj/scripts" "$prj/kernel_xml/dpu" "$prj/kernel_xml/sfm" "$prj/binary_container_1"
cp -f "$trd/prj/Vitis/kernel_xml/dpu/kernel.xml" "$prj/kernel_xml/dpu/"
cp -f "$trd/prj/Vitis/kernel_xml/sfm/kernel.xml" "$prj/kernel_xml/sfm/"
for s in gen_dpu_xo.tcl gen_sfm_xo.tcl bip_proc.tcl package_dpu_kernel.tcl package_sfm_kernel.tcl; do
    cp -f "$trd/prj/Vitis/scripts/$s" "$prj/scripts/"
done
for s in package_dpu_kernel.tcl package_sfm_kernel.tcl; do
    sed -i "s|set path_to_hdl \"../../dpu_ip\"|set path_to_hdl \"$trd/dpu_ip\"|" "$prj/scripts/$s"
done
cp -f "$here/dpu_conf.vh" "$prj/dpu_conf.vh"
cp -f "$here/prj_config"  "$prj/prj_config"

cd "$prj"
echo ">> Packaging DPUCZDX8G kernel"
vivado -mode batch -nojournal -notrace -source scripts/gen_dpu_xo.tcl \
    -tclargs binary_container_1/dpu.xo DPUCZDX8G "$target" "$board" | tee "$build/logs/gen_dpu_xo.log"
echo ">> Packaging softmax kernel"
vivado -mode batch -nojournal -notrace -source scripts/gen_sfm_xo.tcl \
    -tclargs binary_container_1/softmax.xo sfm_xrt_top "$target" "$board" | tee "$build/logs/gen_sfm_xo.log"

# 4. Link ---------------------------------------------------------------------
echo ">> Linking with v++ (this takes 1-2 hours)"
v++ -t "$target" --platform "$xsa" --save-temps --config prj_config \
    --xp "param:compiler.userPostSysLinkOverlayTcl=$trd/prj/Vitis/syslink/strip_interconnects.tcl" \
    -l --temp_dir binary_container_1 --log_dir binary_container_1/logs \
    --package.no_image --remote_ip_cache binary_container_1/ip_cache \
    -o binary_container_1/dpu.xclbin \
    binary_container_1/dpu.xo binary_container_1/softmax.xo

# 5. Collect outputs ----------------------------------------------------------
vpl="binary_container_1/link/vivado/vpl/prj"
cp -f $vpl/prj.gen/sources_1/bd/*/hw_handoff/*.hwh "$out/dpu.hwh"
cp -f $vpl/prj.runs/impl_1/*.bit                    "$out/dpu.bit"
cp -f binary_container_1/dpu.xclbin                 "$out/dpu.xclbin"
arch_json="$(find binary_container_1 -name arch.json | head -n1 || true)"
[[ -n "$arch_json" ]] && cp -f "$arch_json" "$out/arch.json"

# The DPU's DSPs run at double data rate: ap_clk_2 must be exactly 2 x aclk.
# The original hardware/overlay got 300 / 400 MHz and computes garbage.
python3 - "$out/dpu.hwh" <<'PY'
import re, sys
text = open(sys.argv[1], errors="ignore").read()
for mod in re.finditer(r'<MODULE [^>]*MODTYPE="DPUCZDX8G"[^>]*>(.*?)</MODULE>', text, re.S):
    clk = {}
    for port in re.finditer(r"<PORT ([^>]*)>", mod.group(1)):
        a = dict(re.findall(r'(\w+)="([^"]*)"', port.group(1)))
        if a.get("NAME") in ("aclk", "ap_clk_2") and a.get("CLKFREQUENCY"):
            clk[a["NAME"]] = float(a["CLKFREQUENCY"]) / 1e6
    print(f">> DPU clocks: aclk {clk.get('aclk', 0):.0f} MHz, ap_clk_2 {clk.get('ap_clk_2', 0):.0f} MHz")
    if len(clk) != 2 or abs(clk["ap_clk_2"] / clk["aclk"] - 2.0) > 0.01:
        sys.exit("ERROR: ap_clk_2 is not 2 x aclk; this overlay will compute garbage. Check prj_config [clock].")
PY

echo ">> Overlay written to $out"
ls -l "$out"
echo "Compile the model against $out/arch.json so its fingerprint matches this overlay."
