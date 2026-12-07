// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2022.2 (64-bit)
// Tool Version Limit: 2019.12
// Copyright 1986-2022 Xilinx, Inc. All Rights Reserved.
// ==============================================================
// CTRL
// 0x000 : Control signals
//         bit 0  - ap_start (Read/Write/COH)
//         bit 1  - ap_done (Read/COR)
//         bit 2  - ap_idle (Read)
//         bit 3  - ap_ready (Read/COR)
//         bit 7  - auto_restart (Read/Write)
//         bit 9  - interrupt (Read)
//         others - reserved
// 0x004 : Global Interrupt Enable Register
//         bit 0  - Global Interrupt Enable (Read/Write)
//         others - reserved
// 0x008 : IP Interrupt Enable Register (Read/Write)
//         bit 0 - enable ap_done interrupt (Read/Write)
//         bit 1 - enable ap_ready interrupt (Read/Write)
//         others - reserved
// 0x00c : IP Interrupt Status Register (Read/TOW)
//         bit 0 - ap_done (Read/TOW)
//         bit 1 - ap_ready (Read/TOW)
//         others - reserved
// 0x010 : Data signal of width
//         bit 31~0 - width[31:0] (Read/Write)
// 0x014 : reserved
// 0x018 : Data signal of height
//         bit 31~0 - height[31:0] (Read/Write)
// 0x01c : reserved
// 0x020 : Data signal of blc_r
//         bit 15~0 - blc_r[15:0] (Read/Write)
//         others   - reserved
// 0x024 : reserved
// 0x028 : Data signal of blc_gr
//         bit 15~0 - blc_gr[15:0] (Read/Write)
//         others   - reserved
// 0x02c : reserved
// 0x030 : Data signal of blc_gb
//         bit 15~0 - blc_gb[15:0] (Read/Write)
//         others   - reserved
// 0x034 : reserved
// 0x038 : Data signal of blc_b
//         bit 15~0 - blc_b[15:0] (Read/Write)
//         others   - reserved
// 0x03c : reserved
// 0x040 : Data signal of dpc_thresh
//         bit 15~0 - dpc_thresh[15:0] (Read/Write)
//         others   - reserved
// 0x044 : reserved
// 0x048 : Data signal of nr_thresh
//         bit 15~0 - nr_thresh[15:0] (Read/Write)
//         others   - reserved
// 0x04c : reserved
// 0x050 : Data signal of nr_strength
//         bit 7~0 - nr_strength[7:0] (Read/Write)
//         others  - reserved
// 0x054 : reserved
// 0x058 : Data signal of ctrl_flags
//         bit 7~0 - ctrl_flags[7:0] (Read/Write)
//         others  - reserved
// 0x05c : reserved
// 0x060 : Data signal of wb_gain_r
//         bit 15~0 - wb_gain_r[15:0] (Read/Write)
//         others   - reserved
// 0x064 : reserved
// 0x068 : Data signal of wb_gain_g
//         bit 15~0 - wb_gain_g[15:0] (Read/Write)
//         others   - reserved
// 0x06c : reserved
// 0x070 : Data signal of wb_gain_b
//         bit 15~0 - wb_gain_b[15:0] (Read/Write)
//         others   - reserved
// 0x074 : reserved
// 0x078 : Data signal of roi_x0
//         bit 15~0 - roi_x0[15:0] (Read/Write)
//         others   - reserved
// 0x07c : reserved
// 0x0a0 : Data signal of roi_y0
//         bit 15~0 - roi_y0[15:0] (Read/Write)
//         others   - reserved
// 0x0a4 : reserved
// 0x0a8 : Data signal of roi_x1
//         bit 15~0 - roi_x1[15:0] (Read/Write)
//         others   - reserved
// 0x0ac : reserved
// 0x0b0 : Data signal of roi_y1
//         bit 15~0 - roi_y1[15:0] (Read/Write)
//         others   - reserved
// 0x0b4 : reserved
// 0x0b8 : Data signal of stat_sum_r
//         bit 31~0 - stat_sum_r[31:0] (Read)
// 0x0bc : Data signal of stat_sum_r
//         bit 31~0 - stat_sum_r[63:32] (Read)
// 0x0c0 : Control signal of stat_sum_r
//         bit 0  - stat_sum_r_ap_vld (Read/COR)
//         others - reserved
// 0x0d0 : Data signal of stat_sum_g
//         bit 31~0 - stat_sum_g[31:0] (Read)
// 0x0d4 : Data signal of stat_sum_g
//         bit 31~0 - stat_sum_g[63:32] (Read)
// 0x0d8 : Control signal of stat_sum_g
//         bit 0  - stat_sum_g_ap_vld (Read/COR)
//         others - reserved
// 0x0e8 : Data signal of stat_sum_b
//         bit 31~0 - stat_sum_b[31:0] (Read)
// 0x0ec : Data signal of stat_sum_b
//         bit 31~0 - stat_sum_b[63:32] (Read)
// 0x0f0 : Control signal of stat_sum_b
//         bit 0  - stat_sum_b_ap_vld (Read/COR)
//         others - reserved
// 0x100 : Data signal of stat_sum_luma
//         bit 31~0 - stat_sum_luma[31:0] (Read)
// 0x104 : Data signal of stat_sum_luma
//         bit 31~0 - stat_sum_luma[63:32] (Read)
// 0x108 : Control signal of stat_sum_luma
//         bit 0  - stat_sum_luma_ap_vld (Read/COR)
//         others - reserved
// 0x118 : Data signal of stat_px_cnt
//         bit 31~0 - stat_px_cnt[31:0] (Read)
// 0x11c : Control signal of stat_px_cnt
//         bit 0  - stat_px_cnt_ap_vld (Read/COR)
//         others - reserved
// 0x080 ~
// 0x09f : Memory 'ccm' (9 * 16b)
//         Word n : bit [15: 0] - ccm[2n]
//                  bit [31:16] - ccm[2n+1]
// 0x400 ~
// 0x7ff : Memory 'gamma_lut' (1024 * 8b)
//         Word n : bit [ 7: 0] - gamma_lut[4n]
//                  bit [15: 8] - gamma_lut[4n+1]
//                  bit [23:16] - gamma_lut[4n+2]
//                  bit [31:24] - gamma_lut[4n+3]
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XISP_TOP_CTRL_ADDR_AP_CTRL            0x000
#define XISP_TOP_CTRL_ADDR_GIE                0x004
#define XISP_TOP_CTRL_ADDR_IER                0x008
#define XISP_TOP_CTRL_ADDR_ISR                0x00c
#define XISP_TOP_CTRL_ADDR_WIDTH_DATA         0x010
#define XISP_TOP_CTRL_BITS_WIDTH_DATA         32
#define XISP_TOP_CTRL_ADDR_HEIGHT_DATA        0x018
#define XISP_TOP_CTRL_BITS_HEIGHT_DATA        32
#define XISP_TOP_CTRL_ADDR_BLC_R_DATA         0x020
#define XISP_TOP_CTRL_BITS_BLC_R_DATA         16
#define XISP_TOP_CTRL_ADDR_BLC_GR_DATA        0x028
#define XISP_TOP_CTRL_BITS_BLC_GR_DATA        16
#define XISP_TOP_CTRL_ADDR_BLC_GB_DATA        0x030
#define XISP_TOP_CTRL_BITS_BLC_GB_DATA        16
#define XISP_TOP_CTRL_ADDR_BLC_B_DATA         0x038
#define XISP_TOP_CTRL_BITS_BLC_B_DATA         16
#define XISP_TOP_CTRL_ADDR_DPC_THRESH_DATA    0x040
#define XISP_TOP_CTRL_BITS_DPC_THRESH_DATA    16
#define XISP_TOP_CTRL_ADDR_NR_THRESH_DATA     0x048
#define XISP_TOP_CTRL_BITS_NR_THRESH_DATA     16
#define XISP_TOP_CTRL_ADDR_NR_STRENGTH_DATA   0x050
#define XISP_TOP_CTRL_BITS_NR_STRENGTH_DATA   8
#define XISP_TOP_CTRL_ADDR_CTRL_FLAGS_DATA    0x058
#define XISP_TOP_CTRL_BITS_CTRL_FLAGS_DATA    8
#define XISP_TOP_CTRL_ADDR_WB_GAIN_R_DATA     0x060
#define XISP_TOP_CTRL_BITS_WB_GAIN_R_DATA     16
#define XISP_TOP_CTRL_ADDR_WB_GAIN_G_DATA     0x068
#define XISP_TOP_CTRL_BITS_WB_GAIN_G_DATA     16
#define XISP_TOP_CTRL_ADDR_WB_GAIN_B_DATA     0x070
#define XISP_TOP_CTRL_BITS_WB_GAIN_B_DATA     16
#define XISP_TOP_CTRL_ADDR_ROI_X0_DATA        0x078
#define XISP_TOP_CTRL_BITS_ROI_X0_DATA        16
#define XISP_TOP_CTRL_ADDR_ROI_Y0_DATA        0x0a0
#define XISP_TOP_CTRL_BITS_ROI_Y0_DATA        16
#define XISP_TOP_CTRL_ADDR_ROI_X1_DATA        0x0a8
#define XISP_TOP_CTRL_BITS_ROI_X1_DATA        16
#define XISP_TOP_CTRL_ADDR_ROI_Y1_DATA        0x0b0
#define XISP_TOP_CTRL_BITS_ROI_Y1_DATA        16
#define XISP_TOP_CTRL_ADDR_STAT_SUM_R_DATA    0x0b8
#define XISP_TOP_CTRL_BITS_STAT_SUM_R_DATA    64
#define XISP_TOP_CTRL_ADDR_STAT_SUM_R_CTRL    0x0c0
#define XISP_TOP_CTRL_ADDR_STAT_SUM_G_DATA    0x0d0
#define XISP_TOP_CTRL_BITS_STAT_SUM_G_DATA    64
#define XISP_TOP_CTRL_ADDR_STAT_SUM_G_CTRL    0x0d8
#define XISP_TOP_CTRL_ADDR_STAT_SUM_B_DATA    0x0e8
#define XISP_TOP_CTRL_BITS_STAT_SUM_B_DATA    64
#define XISP_TOP_CTRL_ADDR_STAT_SUM_B_CTRL    0x0f0
#define XISP_TOP_CTRL_ADDR_STAT_SUM_LUMA_DATA 0x100
#define XISP_TOP_CTRL_BITS_STAT_SUM_LUMA_DATA 64
#define XISP_TOP_CTRL_ADDR_STAT_SUM_LUMA_CTRL 0x108
#define XISP_TOP_CTRL_ADDR_STAT_PX_CNT_DATA   0x118
#define XISP_TOP_CTRL_BITS_STAT_PX_CNT_DATA   32
#define XISP_TOP_CTRL_ADDR_STAT_PX_CNT_CTRL   0x11c
#define XISP_TOP_CTRL_ADDR_CCM_BASE           0x080
#define XISP_TOP_CTRL_ADDR_CCM_HIGH           0x09f
#define XISP_TOP_CTRL_WIDTH_CCM               16
#define XISP_TOP_CTRL_DEPTH_CCM               9
#define XISP_TOP_CTRL_ADDR_GAMMA_LUT_BASE     0x400
#define XISP_TOP_CTRL_ADDR_GAMMA_LUT_HIGH     0x7ff
#define XISP_TOP_CTRL_WIDTH_GAMMA_LUT         8
#define XISP_TOP_CTRL_DEPTH_GAMMA_LUT         1024

