open_project -reset prj_isp_core
set_top isp_core
add_files isp_blc_dpc_nr.cpp
add_files -tb tb_isp_blc_dpc_nr.cpp

open_solution -reset "sol_kv260" -flow_target vivado
set_part {xck26-sfvc784-2LV-c}
create_clock -period 3.333 -name default

# 1. Chay C Simulation
csim_design
# 2. Tong hop C -> RTL (kiem tra II=1, LUT/BRAM)
csynth_design
# 3. Xuat Vivado IP (.zip) de import vao Block Design
export_design -rtl verilog -format ip_catalog -output isp_core_ip.zip

exit