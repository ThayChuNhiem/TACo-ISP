open_project -reset prj_isp_top
set_top isp_top
add_files isp_top.cpp
add_files -tb tb_isp_top.cpp

open_solution -reset "sol_150mhz" -flow_target vivado
set_part {xck26-sfvc784-2LV-c}
# Chu ky 6.667 ns = 150.0 MHz
create_clock -period 6.667 -name default

# 1. C Simulation
csim_design

# 2. C Synthesis (1080p @150 MHz, II=1)
csynth_design

# 3. Export Vivado IP Catalog (.zip)
export_design -rtl verilog -format ip_catalog -output isp_top_ip.zip

exit