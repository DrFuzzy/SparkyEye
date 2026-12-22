# -----------------------------------------------------------------------------
# create_platform.tcl
#
# Builds a Vivado project for the Kria KR260 and exports an *extensible*
# hardware platform (XSA). Vitis (v++ --link) then inserts the DPUCZDX8G and
# softmax kernels into this platform to produce dpu.bit / dpu.hwh / dpu.xclbin
# for PYNQ-DPU. See hardware/vitis/build_overlay.sh.
#
# Clocks offered to Vitis (only 300 and 600 MHz for the DPU, so v++ cannot pair
# aclk with anything but 2 x aclk; the original overlay's platform also offered
# 150/200/400 MHz and its DPU ended up with ap_clk_2 = 400 MHz, which is wrong):
#   id 0 : 100 MHz  (control / low speed)
#   id 1 : 300 MHz  (DPU aclk, softmax ap_clk)       <- default
#   id 2 : 600 MHz  (DPU ap_clk_2, DSP double-rate clock)
#
# Usage:
#   source /opt/Xilinx/2025.2/Vivado/settings64.sh
#   vivado -mode batch -source hardware/vivado/create_platform.tcl
#   # optional: -tclargs <build_dir>
# -----------------------------------------------------------------------------

set script_dir [file dirname [file normalize [info script]]]
set repo_dir   [file normalize "$script_dir/../.."]

if {[llength $argv] > 0} {
    set build_dir [file normalize [lindex $argv 0]]
} else {
    set build_dir [file normalize "$repo_dir/hardware/build/vivado"]
}

set proj_name   kr260_dpu_platform
set bd_name     design_1
set part        xck26-sfvc784-2LV-c
set board_part  xilinx.com:kr260_som:part0:1.1
set xsa_file    "$build_dir/${proj_name}.xsa"

# ---------------------------------------------------------------- project ----
file mkdir $build_dir
create_project $proj_name "$build_dir/$proj_name" -part $part -force
set_property board_part $board_part [current_project]
set_property board_connections {
    som240_1_connector xilinx.com:kr260_carrier:som240_1_connector:1.0
    som240_2_connector xilinx.com:kr260_carrier:som240_2_connector:1.0
} [current_project]

# ---------------------------------------------------------- block design ----
create_bd_design $bd_name

# Zynq UltraScale+ MPSoC with the KR260 board preset
set ps [create_bd_cell -type ip -vlnv xilinx.com:ip:zynq_ultra_ps_e zynq_ultra_ps_e_0]
apply_bd_automation -rule xilinx.com:bd_rule:zynq_ultra_ps_e \
    -config {apply_board_preset "1"} $ps

# Only HPM0_LPD (for the interrupt controller) and PL clock 0 are enabled
# here; Vitis enables the HP/HPC/HPM ports it needs at link time.
set_property -dict [list \
    CONFIG.PSU__USE__M_AXI_GP0 {0} \
    CONFIG.PSU__USE__M_AXI_GP1 {0} \
    CONFIG.PSU__USE__M_AXI_GP2 {1} \
    CONFIG.PSU__USE__IRQ0 {1} \
    CONFIG.PSU__FPGA_PL0_ENABLE {1} \
    CONFIG.PSU__CRL_APB__PL0_REF_CTRL__FREQMHZ {100} \
] $ps

# Clock wizard: 100 / 300 / 600 MHz from pl_clk0
set clk [create_bd_cell -type ip -vlnv xilinx.com:ip:clk_wiz clk_wiz_0]
# The input frequency is propagated from pl_clk0 (99.999 MHz in practice),
# so CONFIG.PRIM_IN_FREQ is deliberately not set here.
set_property -dict [list \
    CONFIG.PRIM_SOURCE {Global_buffer} \
    CONFIG.NUM_OUT_CLKS {3} \
    CONFIG.CLKOUT2_USED {true} \
    CONFIG.CLKOUT3_USED {true} \
    CONFIG.CLKOUT1_REQUESTED_OUT_FREQ {100.000} \
    CONFIG.CLKOUT2_REQUESTED_OUT_FREQ {300.000} \
    CONFIG.CLKOUT3_REQUESTED_OUT_FREQ {600.000} \
    CONFIG.USE_RESET {true} \
    CONFIG.RESET_TYPE {ACTIVE_LOW} \
    CONFIG.RESET_PORT {resetn} \
    CONFIG.USE_LOCKED {true} \
] $clk
connect_bd_net [get_bd_pins $ps/pl_clk0]    [get_bd_pins $clk/clk_in1]
connect_bd_net [get_bd_pins $ps/pl_resetn0] [get_bd_pins $clk/resetn]

# One processor system reset per clock
foreach idx {0 1 2} out {clk_out1 clk_out2 clk_out3} {
    set rst [create_bd_cell -type ip -vlnv xilinx.com:ip:proc_sys_reset proc_sys_reset_$idx]
    connect_bd_net [get_bd_pins $clk/$out]       [get_bd_pins $rst/slowest_sync_clk]
    connect_bd_net [get_bd_pins $clk/locked]     [get_bd_pins $rst/dcm_locked]
    connect_bd_net [get_bd_pins $ps/pl_resetn0]  [get_bd_pins $rst/ext_reset_in]
}

# Interrupt controller for kernel interrupts (Vitis connects to intr[])
set intc [create_bd_cell -type ip -vlnv xilinx.com:ip:axi_intc axi_intc_0]
set_property -dict [list CONFIG.C_IRQ_CONNECTION {1} CONFIG.C_ASYNC_INTR {0xFFFFFFFF}] $intc
connect_bd_net [get_bd_pins $intc/irq] [get_bd_pins $ps/pl_ps_irq0]

# Clock the LPD master and the intc from the 100 MHz domain
connect_bd_net [get_bd_pins $clk/clk_out1] [get_bd_pins $ps/maxihpm0_lpd_aclk]
apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config [list \
    Clk_master {/clk_wiz_0/clk_out1 (100 MHz)} \
    Clk_slave  {/clk_wiz_0/clk_out1 (100 MHz)} \
    Clk_xbar   {/clk_wiz_0/clk_out1 (100 MHz)} \
    Master     {/zynq_ultra_ps_e_0/M_AXI_HPM0_LPD} \
    Slave      {/axi_intc_0/s_axi} \
    ddr_seg    {Auto} \
    intc_ip    {New AXI Interconnect} \
    master_apm {0} \
] [get_bd_intf_pins $intc/s_axi]

# --------------------------------------------------- platform properties ----
set_property PFM_NAME "xilinx.com:kr260:${proj_name}:1.0" \
    [get_files [current_bd_design].bd]

set_property PFM.CLOCK {
    clk_out1 {id "0" is_default "false" proc_sys_reset "/proc_sys_reset_0" status "fixed" freq_hz "100000000"}
    clk_out2 {id "1" is_default "true"  proc_sys_reset "/proc_sys_reset_1" status "fixed" freq_hz "300000000"}
    clk_out3 {id "2" is_default "false" proc_sys_reset "/proc_sys_reset_2" status "fixed" freq_hz "600000000"}
} $clk

set_property PFM.AXI_PORT {
    M_AXI_HPM0_FPD {memport "M_AXI_GP" sptag "" memory ""}
    M_AXI_HPM1_FPD {memport "M_AXI_GP" sptag "" memory ""}
    S_AXI_HPC0_FPD {memport "S_AXI_HP" sptag "HPC0" memory ""}
    S_AXI_HPC1_FPD {memport "S_AXI_HP" sptag "HPC1" memory ""}
    S_AXI_HP0_FPD  {memport "S_AXI_HP" sptag "HP0"  memory ""}
    S_AXI_HP1_FPD  {memport "S_AXI_HP" sptag "HP1"  memory ""}
    S_AXI_HP2_FPD  {memport "S_AXI_HP" sptag "HP2"  memory ""}
    S_AXI_HP3_FPD  {memport "S_AXI_HP" sptag "HP3"  memory ""}
} $ps

set_property PFM.IRQ {intr {id 0 range 32}} $intc

set_property platform.extensible                    true      [current_project]
set_property platform.design_intent.embedded        true      [current_project]
set_property platform.design_intent.server_managed  false     [current_project]
set_property platform.design_intent.external_host   false     [current_project]
set_property platform.design_intent.datacenter      false     [current_project]
set_property platform.default_output_type           "sd_card" [current_project]
set_property platform.board_id                      "kr260"   [current_project]
set_property platform.name                          $proj_name [current_project]
set_property platform.vendor                        "xilinx.com" [current_project]
set_property platform.version                       "1.0"     [current_project]

# --------------------------------------------------------------- generate ----
assign_bd_address
validate_bd_design
regenerate_bd_layout
save_bd_design

set bd_file [get_files "${bd_name}.bd"]
generate_target all $bd_file
set wrapper [make_wrapper -files $bd_file -top]
add_files -norecurse $wrapper
set_property top ${bd_name}_wrapper [current_fileset]
update_compile_order -fileset sources_1

# Extensible platform: no bitstream, Vitis implements the design at link time
write_hw_platform -hw -force -file $xsa_file
validate_hw_platform $xsa_file

puts "INFO: platform written to $xsa_file"
