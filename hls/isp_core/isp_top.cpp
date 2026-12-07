#include "isp_top.h"

static inline uint16_t clamp10(int v) {
#pragma HLS INLINE
    if (v < 0)    return 0;
    if (v > 1023) return 1023;
    return (uint16_t)v;
}

static inline uint8_t clamp8(int v) {
#pragma HLS INLINE
    if (v < 0)   return 0;
    if (v > 255) return 255;
    return (uint8_t)v;
}

// =========================================================================
// TANG 1: BLC + DPC/NR 5x5 PHAN XA BIEN (BORDER_REFLECT_101)
// =========================================================================
static void stage_blc_dpc_nr_5x5(
    hls::stream<axis16_t>& s_axis,
    hls::stream<RawPx>& strm_raw,
    int width,
    int height,
    uint16_t blc_r,
    uint16_t blc_gr,
    uint16_t blc_gb,
    uint16_t blc_b,
    uint16_t dpc_thresh,
    uint16_t nr_thresh,
    uint8_t  nr_strength,
    uint8_t  ctrl_flags
) {
    uint16_t blc[4] = {blc_r, blc_gr, blc_gb, blc_b};
#pragma HLS ARRAY_PARTITION variable=blc complete dim=1

    bool en_dpc = (ctrl_flags & 0x01) != 0;
    bool en_nr  = (ctrl_flags & 0x02) != 0;

    static uint16_t lb[4][MAX_WIDTH];
#pragma HLS ARRAY_PARTITION variable=lb complete dim=1
#pragma HLS BIND_STORAGE variable=lb type=ram_s2p impl=bram

    uint16_t win[5][5];
#pragma HLS ARRAY_PARTITION variable=win complete dim=0

    for (int r = 0; r < height + 2; ++r) {
#pragma HLS LOOP_TRIPCOUNT min=66 max=1082
        for (int c = 0; c < width + 2; ++c) {
#pragma HLS LOOP_TRIPCOUNT min=66 max=1922
#pragma HLS PIPELINE II=1
#pragma HLS DEPENDENCE variable=lb inter false

            uint16_t cur_px = 0;
            uint16_t t0 = 0, t1 = 0, t2 = 0, t3 = 0;

            if (c < width) {
                t0 = lb[0][c];
                t1 = lb[1][c];
                t2 = lb[2][c];
                t3 = lb[3][c];

                if (r < height) {
                    axis16_t in_pkt = s_axis.read();
                    int phase = ((r & 1) << 1) | (c & 1);
                    cur_px = clamp10((int)(in_pkt.data & 0x3FF) - (int)blc[phase]);

                    lb[0][c] = t1;
                    lb[1][c] = t2;
                    lb[2][c] = t3;
                    lb[3][c] = cur_px;
                }

                if (r >= 2) {
                    uint16_t col[5];
#pragma HLS ARRAY_PARTITION variable=col complete dim=1
                    if (r == 2) {
                        col[0] = cur_px; col[1] = t3; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r == 3) {
                        col[0] = t2;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r < height) {
                        col[0] = t0;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r == height) {
                        col[0] = t0;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = t2;
                    } else {
                        col[0] = t1;     col[1] = t2; col[2] = t3; col[3] = t2; col[4] = t1;
                    }

                    for (int k = 0; k < 5; ++k) {
#pragma HLS UNROLL
                        win[k][0] = win[k][1];
                        win[k][1] = win[k][2];
                        win[k][2] = win[k][3];
                        win[k][3] = win[k][4];
                        win[k][4] = col[k];
                    }
                }
            }

            if (r >= 2 && c >= 2) {
                uint16_t w[5][5];
#pragma HLS ARRAY_PARTITION variable=w complete dim=0
                for (int k = 0; k < 5; ++k) {
#pragma HLS UNROLL
                    if (c == 2) {
                        w[k][0] = win[k][4]; w[k][1] = win[k][3]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c == 3) {
                        w[k][0] = win[k][2]; w[k][1] = win[k][1]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c < width) {
                        w[k][0] = win[k][0]; w[k][1] = win[k][1]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c == width) {
                        w[k][0] = win[k][1]; w[k][1] = win[k][2]; w[k][2] = win[k][3]; w[k][3] = win[k][4]; w[k][4] = win[k][3];
                    } else {
                        w[k][0] = win[k][2]; w[k][1] = win[k][3]; w[k][2] = win[k][4]; w[k][3] = win[k][3]; w[k][4] = win[k][2];
                    }
                }

                uint16_t center = w[2][2];
                uint16_t n[8] = {
                    w[0][0], w[0][2], w[0][4],
                    w[2][0],          w[2][4],
                    w[4][0], w[4][2], w[4][4]
                };
#pragma HLS ARRAY_PARTITION variable=n complete dim=1

                uint16_t n_min = 1023, n_max = 0;
                int sum8 = 0;
                for (int i = 0; i < 8; ++i) {
#pragma HLS UNROLL
                    if (n[i] < n_min) n_min = n[i];
                    if (n[i] > n_max) n_max = n[i];
                    sum8 += (int)n[i];
                }

                uint16_t n_avg = (uint16_t)((sum8 + 4) >> 3);
                bool is_hot  = ((int)center > (int)n_max + (int)dpc_thresh);
                bool is_dead = ((int)center + (int)dpc_thresh < (int)n_min);
                uint16_t p_dpc = (en_dpc && (is_hot || is_dead)) ? n_avg : center;

                uint16_t p_out = p_dpc;
                if (en_nr && nr_strength > 0) {
                    int acc = 0;
                    for (int i = 0; i < 8; ++i) {
#pragma HLS UNROLL
                        int diff = (int)n[i] - (int)p_dpc;
                        if (diff < 0) diff = -diff;
                        acc += (diff <= (int)nr_thresh) ? (int)n[i] : (int)p_dpc;
                    }
                    int p_smooth = (acc + 4) >> 3;
                    int s = (nr_strength > 16) ? 16 : (int)nr_strength;
                    p_out = (uint16_t)(((16 - s) * (int)p_dpc + s * p_smooth + 8) >> 4);
                }

                int out_r = r - 2;
                int out_c = c - 2;
                RawPx pkt;
                pkt.data = p_out;
                pkt.user = (out_r == 0 && out_c == 0) ? 1 : 0;
                pkt.last = (out_c == width - 1) ? 1 : 0;
                strm_raw.write(pkt);
            }
        }
    }
}

// =========================================================================
// TANG 2: DEMOSAIC MALVAR-HE-CUTLER 5x5 (BAYER RGGB -> RGB 10-BIT)
// =========================================================================
static void stage_demosaic_malvar_5x5(
    hls::stream<RawPx>& strm_raw,
    hls::stream<Rgb10Px>& strm_rgb10,
    int width,
    int height
) {
    static uint16_t lb[4][MAX_WIDTH];
#pragma HLS ARRAY_PARTITION variable=lb complete dim=1
#pragma HLS BIND_STORAGE variable=lb type=ram_s2p impl=bram

    uint16_t win[5][5];
#pragma HLS ARRAY_PARTITION variable=win complete dim=0

    for (int r = 0; r < height + 2; ++r) {
#pragma HLS LOOP_TRIPCOUNT min=66 max=1082
        for (int c = 0; c < width + 2; ++c) {
#pragma HLS LOOP_TRIPCOUNT min=66 max=1922
#pragma HLS PIPELINE II=1
#pragma HLS DEPENDENCE variable=lb inter false

            uint16_t cur_px = 0;
            uint16_t t0 = 0, t1 = 0, t2 = 0, t3 = 0;

            if (c < width) {
                t0 = lb[0][c];
                t1 = lb[1][c];
                t2 = lb[2][c];
                t3 = lb[3][c];

                if (r < height) {
                    RawPx in_pkt = strm_raw.read();
                    cur_px = in_pkt.data;

                    lb[0][c] = t1;
                    lb[1][c] = t2;
                    lb[2][c] = t3;
                    lb[3][c] = cur_px;
                }

                if (r >= 2) {
                    uint16_t col[5];
#pragma HLS ARRAY_PARTITION variable=col complete dim=1
                    if (r == 2) {
                        col[0] = cur_px; col[1] = t3; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r == 3) {
                        col[0] = t2;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r < height) {
                        col[0] = t0;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r == height) {
                        col[0] = t0;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = t2;
                    } else {
                        col[0] = t1;     col[1] = t2; col[2] = t3; col[3] = t2; col[4] = t1;
                    }

                    for (int k = 0; k < 5; ++k) {
#pragma HLS UNROLL
                        win[k][0] = win[k][1];
                        win[k][1] = win[k][2];
                        win[k][2] = win[k][3];
                        win[k][3] = win[k][4];
                        win[k][4] = col[k];
                    }
                }
            }

            if (r >= 2 && c >= 2) {
                uint16_t w[5][5];
#pragma HLS ARRAY_PARTITION variable=w complete dim=0
                for (int k = 0; k < 5; ++k) {
#pragma HLS UNROLL
                    if (c == 2) {
                        w[k][0] = win[k][4]; w[k][1] = win[k][3]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c == 3) {
                        w[k][0] = win[k][2]; w[k][1] = win[k][1]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c < width) {
                        w[k][0] = win[k][0]; w[k][1] = win[k][1]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c == width) {
                        w[k][0] = win[k][1]; w[k][1] = win[k][2]; w[k][2] = win[k][3]; w[k][3] = win[k][4]; w[k][4] = win[k][3];
                    } else {
                        w[k][0] = win[k][2]; w[k][1] = win[k][3]; w[k][2] = win[k][4]; w[k][3] = win[k][3]; w[k][4] = win[k][2];
                    }
                }

                // 4 bo loc Malvar-He-Cutler 5x5 tinh song song (khong chia)
                int c00 = w[2][2];
                int cross1 = (int)w[1][2] + (int)w[3][2] + (int)w[2][1] + (int)w[2][3];
                int cross2 = (int)w[0][2] + (int)w[4][2] + (int)w[2][0] + (int)w[2][4];
                int diag1  = (int)w[1][1] + (int)w[1][3] + (int)w[3][1] + (int)w[3][3];
                int horiz1 = (int)w[2][1] + (int)w[2][3];
                int vert1  = (int)w[1][2] + (int)w[3][2];
                int horiz2 = (int)w[2][0] + (int)w[2][4];
                int vert2  = (int)w[0][2] + (int)w[4][2];

                // 1) G tai vi tri R hoac B (mau so 8 -> >> 3)
                uint16_t g_at_rb = clamp10((4 * c00 + 2 * cross1 - cross2 + 4) >> 3);

                // 2) R/B tai G khi kenh can noi suy nam ngang (mau so 16 -> >> 4)
                uint16_t interp_hv = clamp10((10 * c00 + 8 * horiz1 - 2 * (diag1 + horiz2) + vert2 + 8) >> 4);

                // 3) R/B tai G khi kenh can noi suy nam doc (mau so 16 -> >> 4)
                uint16_t interp_vh = clamp10((10 * c00 + 8 * vert1 - 2 * (diag1 + vert2) + horiz2 + 8) >> 4);

                // 4) R tai B hoac B tai R (4 goc cheo, mau so 16 -> >> 4)
                uint16_t interp_diag = clamp10((12 * c00 + 4 * diag1 - 3 * cross2 + 8) >> 4);

                int out_r = r - 2;
                int out_c = c - 2;
                int phase = ((out_r & 1) << 1) | (out_c & 1);

                uint16_t r10 = 0, g10 = 0, b10 = 0;
                if (phase == 0) {        // R
                    r10 = (uint16_t)c00; g10 = g_at_rb;      b10 = interp_diag;
                } else if (phase == 1) { // Gr (hang R, cot B)
                    r10 = interp_hv;     g10 = (uint16_t)c00; b10 = interp_vh;
                } else if (phase == 2) { // Gb (hang B, cot R)
                    r10 = interp_vh;     g10 = (uint16_t)c00; b10 = interp_hv;
                } else {                 // B
                    r10 = interp_diag;   g10 = g_at_rb;      b10 = (uint16_t)c00;
                }

                Rgb10Px out_px;
                out_px.r    = r10;
                out_px.g    = g10;
                out_px.b    = b10;
                out_px.user = (out_r == 0 && out_c == 0) ? 1 : 0;
                out_px.last = (out_c == width - 1) ? 1 : 0;
                strm_rgb10.write(out_px);
            }
        }
    }
}

// =========================================================================
// TANG 3: THONG KE AWB/AE + WHITE BALANCE + CCM 3x3 + LUT TONE 10->8 BIT
// =========================================================================
static void stage_wb_ccm_lut_stats(
    hls::stream<Rgb10Px>& strm_rgb10,
    hls::stream<axis24_t>& m_axis,
    int width,
    int height,
    uint8_t  ctrl_flags,
    uint16_t wb_gain_r,
    uint16_t wb_gain_g,
    uint16_t wb_gain_b,
    const int16_t ccm[9],
    const uint8_t gamma_lut[1024],
    uint16_t roi_x0,
    uint16_t roi_y0,
    uint16_t roi_x1,
    uint16_t roi_y1,
    uint64_t* stat_sum_r,
    uint64_t* stat_sum_g,
    uint64_t* stat_sum_b,
    uint64_t* stat_sum_luma,
    uint32_t* stat_px_cnt
) {
    bool en_wb  = (ctrl_flags & 0x04) != 0;
    bool en_ccm = (ctrl_flags & 0x08) != 0;
    bool en_lut = (ctrl_flags & 0x10) != 0;

    // Nhan ban LUT sang 3 bang LUTRAM doc lap de tra cuu 3 kenh cung 1 chu ky
    uint8_t lut_r[1024];
    uint8_t lut_g[1024];
    uint8_t lut_b[1024];
#pragma HLS BIND_STORAGE variable=lut_r type=ram_1p impl=lutram
#pragma HLS BIND_STORAGE variable=lut_g type=ram_1p impl=lutram
#pragma HLS BIND_STORAGE variable=lut_b type=ram_1p impl=lutram

    for (int i = 0; i < 1024; ++i) {
#pragma HLS PIPELINE II=1
        uint8_t val = gamma_lut[i];
        lut_r[i] = val;
        lut_g[i] = val;
        lut_b[i] = val;
    }

    int16_t m00 = ccm[0], m01 = ccm[1], m02 = ccm[2];
    int16_t m10 = ccm[3], m11 = ccm[4], m12 = ccm[5];
    int16_t m20 = ccm[6], m21 = ccm[7], m22 = ccm[8];

    uint16_t x0 = roi_x0;
    uint16_t y0 = roi_y0;
    uint16_t x1 = (roi_x1 == 0 || roi_x1 > (uint16_t)width)  ? (uint16_t)width  : roi_x1;
    uint16_t y1 = (roi_y1 == 0 || roi_y1 > (uint16_t)height) ? (uint16_t)height : roi_y1;

    uint64_t acc_r = 0, acc_g = 0, acc_b = 0, acc_y = 0;
    uint32_t cnt_px = 0;

    for (int r = 0; r < height; ++r) {
#pragma HLS LOOP_TRIPCOUNT min=64 max=1080
        for (int c = 0; c < width; ++c) {
#pragma HLS LOOP_TRIPCOUNT min=64 max=1920
#pragma HLS PIPELINE II=1

            Rgb10Px in_px = strm_rgb10.read();
            uint16_t r_lin = in_px.r;
            uint16_t g_lin = in_px.g;
            uint16_t b_lin = in_px.b;

            // 1. Khoi thong ke AWB/AE (tapped pre-WB trong ROI)
            if ((uint16_t)c >= x0 && (uint16_t)c < x1 &&
                (uint16_t)r >= y0 && (uint16_t)r < y1) {
                uint32_t luma = ((uint32_t)r_lin + ((uint32_t)g_lin << 1) + (uint32_t)b_lin) >> 2;
                acc_r  += r_lin;
                acc_g  += g_lin;
                acc_b  += b_lin;
                acc_y  += luma;
                cnt_px += 1;
            }

            // 2. White Balance (Q4.12)
            uint16_t r_wb = r_lin, g_wb = g_lin, b_wb = b_lin;
            if (en_wb) {
                r_wb = clamp10(((int)r_lin * (int)wb_gain_r + 2048) >> 12);
                g_wb = clamp10(((int)g_lin * (int)wb_gain_g + 2048) >> 12);
                b_wb = clamp10(((int)b_lin * (int)wb_gain_b + 2048) >> 12);
            }

            // 3. Color Correction Matrix 3x3 (Q4.12 signed)
            uint16_t r_ccm = r_wb, g_ccm = g_wb, b_ccm = b_wb;
            if (en_ccm) {
                int rr = ((int)m00 * (int)r_wb + (int)m01 * (int)g_wb + (int)m02 * (int)b_wb + 2048) >> 12;
                int gg = ((int)m10 * (int)r_wb + (int)m11 * (int)g_wb + (int)m12 * (int)b_wb + 2048) >> 12;
                int bb = ((int)m20 * (int)r_wb + (int)m21 * (int)g_wb + (int)m22 * (int)b_wb + 2048) >> 12;
                r_ccm = clamp10(rr);
                g_ccm = clamp10(gg);
                b_ccm = clamp10(bb);
            }

            // 4. LUT Tone / Gamma 10-bit -> 8-bit
            uint8_t r8, g8, b8;
            if (en_lut) {
                r8 = lut_r[r_ccm];
                g8 = lut_g[g_ccm];
                b8 = lut_b[b_ccm];
            } else {
                r8 = clamp8(r_ccm >> 2);
                g8 = clamp8(g_ccm >> 2);
                b8 = clamp8(b_ccm >> 2);
            }

            axis24_t out_pkt;
            out_pkt.data = ((uint32_t)b8 << 16) | ((uint32_t)g8 << 8) | (uint32_t)r8;
            out_pkt.keep = 0x7;
            out_pkt.strb = 0x7;
            out_pkt.user = in_px.user;
            out_pkt.last = in_px.last;
            out_pkt.id   = 0;
            out_pkt.dest = 0;
            m_axis.write(out_pkt);
        }
    }

    *stat_sum_r    = acc_r;
    *stat_sum_g    = acc_g;
    *stat_sum_b    = acc_b;
    *stat_sum_luma = acc_y;
    *stat_px_cnt   = cnt_px;
}

// =========================================================================
// TOP-LEVEL DATAFLOW PIPELINE
// =========================================================================
void isp_top(
    hls::stream<axis16_t>& s_axis,
    hls::stream<axis24_t>& m_axis,
    int width,
    int height,
    uint16_t blc_r,
    uint16_t blc_gr,
    uint16_t blc_gb,
    uint16_t blc_b,
    uint16_t dpc_thresh,
    uint16_t nr_thresh,
    uint8_t  nr_strength,
    uint8_t  ctrl_flags,
    uint16_t wb_gain_r,
    uint16_t wb_gain_g,
    uint16_t wb_gain_b,
    const int16_t ccm[9],
    const uint8_t gamma_lut[1024],
    uint16_t roi_x0,
    uint16_t roi_y0,
    uint16_t roi_x1,
    uint16_t roi_y1,
    uint64_t* stat_sum_r,
    uint64_t* stat_sum_g,
    uint64_t* stat_sum_b,
    uint64_t* stat_sum_luma,
    uint32_t* stat_px_cnt
) {
#pragma HLS INTERFACE axis      port=s_axis
#pragma HLS INTERFACE axis      port=m_axis
#pragma HLS INTERFACE s_axilite port=width         bundle=CTRL
#pragma HLS INTERFACE s_axilite port=height        bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_r         bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_gr        bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_gb        bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_b         bundle=CTRL
#pragma HLS INTERFACE s_axilite port=dpc_thresh    bundle=CTRL
#pragma HLS INTERFACE s_axilite port=nr_thresh     bundle=CTRL
#pragma HLS INTERFACE s_axilite port=nr_strength   bundle=CTRL
#pragma HLS INTERFACE s_axilite port=ctrl_flags    bundle=CTRL
#pragma HLS INTERFACE s_axilite port=wb_gain_r     bundle=CTRL
#pragma HLS INTERFACE s_axilite port=wb_gain_g     bundle=CTRL
#pragma HLS INTERFACE s_axilite port=wb_gain_b     bundle=CTRL
#pragma HLS INTERFACE s_axilite port=ccm           bundle=CTRL
#pragma HLS INTERFACE s_axilite port=gamma_lut     bundle=CTRL
#pragma HLS INTERFACE s_axilite port=roi_x0        bundle=CTRL
#pragma HLS INTERFACE s_axilite port=roi_y0        bundle=CTRL
#pragma HLS INTERFACE s_axilite port=roi_x1        bundle=CTRL
#pragma HLS INTERFACE s_axilite port=roi_y1        bundle=CTRL
#pragma HLS INTERFACE s_axilite port=stat_sum_r    bundle=CTRL
#pragma HLS INTERFACE s_axilite port=stat_sum_g    bundle=CTRL
#pragma HLS INTERFACE s_axilite port=stat_sum_b    bundle=CTRL
#pragma HLS INTERFACE s_axilite port=stat_sum_luma bundle=CTRL
#pragma HLS INTERFACE s_axilite port=stat_px_cnt   bundle=CTRL
#pragma HLS INTERFACE s_axilite port=return        bundle=CTRL

#pragma HLS DATAFLOW

    hls::stream<RawPx>   strm_raw("strm_raw");
    hls::stream<Rgb10Px> strm_rgb10("strm_rgb10");
#pragma HLS STREAM variable=strm_raw   depth=16
#pragma HLS STREAM variable=strm_rgb10 depth=16

    stage_blc_dpc_nr_5x5(
        s_axis, strm_raw, width, height,
        blc_r, blc_gr, blc_gb, blc_b,
        dpc_thresh, nr_thresh, nr_strength, ctrl_flags
    );

    stage_demosaic_malvar_5x5(
        strm_raw, strm_rgb10, width, height
    );

    stage_wb_ccm_lut_stats(
        strm_rgb10, m_axis, width, height, ctrl_flags,
        wb_gain_r, wb_gain_g, wb_gain_b, ccm, gamma_lut,
        roi_x0, roi_y0, roi_x1, roi_y1,
        stat_sum_r, stat_sum_g, stat_sum_b, stat_sum_luma, stat_px_cnt
    );
}