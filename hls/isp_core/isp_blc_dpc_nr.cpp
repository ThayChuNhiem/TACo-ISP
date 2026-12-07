#include "isp_blc_dpc_nr.h"

static inline uint16_t apply_blc(uint16_t raw, int r, int c, const IspConfig& cfg) {
#pragma HLS INLINE
    int phase = ((r & 1) << 1) | (c & 1);
    int v = (int)(raw & 0x3FF) - (int)cfg.blc[phase];
    if (v < 0)    v = 0;
    if (v > 1023) v = 1023;
    return (uint16_t)v;
}

static inline uint16_t dpc_nr_5x5_kernel(const uint16_t w[5][5], const IspConfig& cfg) {
#pragma HLS INLINE
    const uint16_t center = w[2][2];

    // 8 lan can CUNG MAU BAYER cach tam dung 2 pixel
    uint16_t n[8] = {
        w[0][0], w[0][2], w[0][4],
        w[2][0],          w[2][4],
        w[4][0], w[4][2], w[4][4]
    };
#pragma HLS ARRAY_PARTITION variable=n complete dim=1

    uint16_t n_min = 1023;
    uint16_t n_max = 0;
    int sum8 = 0;

    for (int i = 0; i < 8; ++i) {
#pragma HLS UNROLL
        if (n[i] < n_min) n_min = n[i];
        if (n[i] > n_max) n_max = n[i];
        sum8 += (int)n[i];
    }

    // 1. DPC (Defective Pixel Correction)
    uint16_t n_avg = (uint16_t)((sum8 + 4) >> 3);
    bool is_hot  = ((int)center > (int)n_max + (int)cfg.dpc_thresh);
    bool is_dead = ((int)center + (int)cfg.dpc_thresh < (int)n_min);
    uint16_t p_dpc = (cfg.enable_dpc && (is_hot || is_dead)) ? n_avg : center;

    // 2. NR (Edge-Preserving Sigma Filter, khong dung phep chia)
    uint16_t p_out = p_dpc;
    if (cfg.enable_nr && cfg.nr_strength > 0) {
        int acc = 0;
        for (int i = 0; i < 8; ++i) {
#pragma HLS UNROLL
            int diff = (int)n[i] - (int)p_dpc;
            if (diff < 0) diff = -diff;
            acc += (diff <= (int)cfg.nr_thresh) ? (int)n[i] : (int)p_dpc;
        }
        int p_smooth = (acc + 4) >> 3;
        int s = (cfg.nr_strength > 16) ? 16 : (int)cfg.nr_strength;
        p_out = (uint16_t)(((16 - s) * (int)p_dpc + s * p_smooth + 8) >> 4);
    }

    return p_out;
}

void stage_blc_dpc_nr_5x5(
    hls::stream<axis16_t>& s_axis,
    hls::stream<axis16_t>& m_axis,
    int width,
    int height,
    const IspConfig& cfg
) {
    // 4 hang Line Buffer luu truoc hang hien tai -> ghep thanh 5 hang
    static uint16_t lb[4][MAX_WIDTH];
#pragma HLS ARRAY_PARTITION variable=lb complete dim=1
#pragma HLS BIND_STORAGE variable=lb type=ram_s2p impl=bram

    // Cua so truot ngang 5x5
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
                    cur_px = apply_blc((uint16_t)in_pkt.data, r, c, cfg);

                    lb[0][c] = t1;
                    lb[1][c] = t2;
                    lb[2][c] = t3;
                    lb[3][c] = cur_px;
                }

                // Phan xa bien doc (BORDER_REFLECT_101)
                if (r >= 2) {
                    uint16_t col[5];
#pragma HLS ARRAY_PARTITION variable=col complete dim=1

                    if (r == 2) {              // out_r = 0 -> hang {2, 1, 0, 1, 2}
                        col[0] = cur_px; col[1] = t3; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r == 3) {       // out_r = 1 -> hang {1, 0, 1, 2, 3}
                        col[0] = t2;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r < height) {   // out_r = 2..H-3
                        col[0] = t0;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = cur_px;
                    } else if (r == height) {  // out_r = H-2 -> hang {H-4, H-3, H-2, H-1, H-2}
                        col[0] = t0;     col[1] = t1; col[2] = t2; col[3] = t3; col[4] = t2;
                    } else {                   // out_r = H-1 -> hang {H-3, H-2, H-1, H-2, H-3}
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

            // Phan xa bien ngang (BORDER_REFLECT_101) & xuat pixel
            if (r >= 2 && c >= 2) {
                uint16_t w[5][5];
#pragma HLS ARRAY_PARTITION variable=w complete dim=0

                for (int k = 0; k < 5; ++k) {
#pragma HLS UNROLL
                    if (c == 2) {              // out_c = 0 -> cot {2, 1, 0, 1, 2}
                        w[k][0] = win[k][4]; w[k][1] = win[k][3]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c == 3) {       // out_c = 1 -> cot {1, 0, 1, 2, 3}
                        w[k][0] = win[k][2]; w[k][1] = win[k][1]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c < width) {    // out_c = 2..W-3
                        w[k][0] = win[k][0]; w[k][1] = win[k][1]; w[k][2] = win[k][2]; w[k][3] = win[k][3]; w[k][4] = win[k][4];
                    } else if (c == width) {   // out_c = W-2 -> cot {W-4, W-3, W-2, W-1, W-2}
                        w[k][0] = win[k][1]; w[k][1] = win[k][2]; w[k][2] = win[k][3]; w[k][3] = win[k][4]; w[k][4] = win[k][3];
                    } else {                   // out_c = W-1 -> cot {W-3, W-2, W-1, W-2, W-3}
                        w[k][0] = win[k][2]; w[k][1] = win[k][3]; w[k][2] = win[k][4]; w[k][3] = win[k][3]; w[k][4] = win[k][2];
                    }
                }

                uint16_t out_px = dpc_nr_5x5_kernel(w, cfg);

                int out_r = r - 2;
                int out_c = c - 2;

                axis16_t out_pkt;
                out_pkt.data = out_px;
                out_pkt.keep = 0x3;
                out_pkt.strb = 0x3;
                out_pkt.user = (out_r == 0 && out_c == 0) ? 1 : 0; // SOF
                out_pkt.last = (out_c == width - 1) ? 1 : 0;       // EOL
                out_pkt.id   = 0;
                out_pkt.dest = 0;
                m_axis.write(out_pkt);
            }
        }
    }
}

void isp_core(
    hls::stream<axis16_t>& s_axis,
    hls::stream<axis16_t>& m_axis,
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
#pragma HLS INTERFACE axis      port=s_axis
#pragma HLS INTERFACE axis      port=m_axis
#pragma HLS INTERFACE s_axilite port=width       bundle=CTRL
#pragma HLS INTERFACE s_axilite port=height      bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_r       bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_gr      bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_gb      bundle=CTRL
#pragma HLS INTERFACE s_axilite port=blc_b       bundle=CTRL
#pragma HLS INTERFACE s_axilite port=dpc_thresh  bundle=CTRL
#pragma HLS INTERFACE s_axilite port=nr_thresh   bundle=CTRL
#pragma HLS INTERFACE s_axilite port=nr_strength bundle=CTRL
#pragma HLS INTERFACE s_axilite port=ctrl_flags  bundle=CTRL
#pragma HLS INTERFACE s_axilite port=return      bundle=CTRL

    IspConfig cfg;
    cfg.blc[0]      = blc_r;
    cfg.blc[1]      = blc_gr;
    cfg.blc[2]      = blc_gb;
    cfg.blc[3]      = blc_b;
    cfg.dpc_thresh  = dpc_thresh;
    cfg.nr_thresh   = nr_thresh;
    cfg.nr_strength = nr_strength;
    cfg.enable_dpc  = (ctrl_flags & 0x1) ? 1 : 0;
    cfg.enable_nr   = (ctrl_flags & 0x2) ? 1 : 0;

    stage_blc_dpc_nr_5x5(s_axis, m_axis, width, height, cfg);
}