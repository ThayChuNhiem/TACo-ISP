#include <iostream>
#include <vector>
#include <cstdlib>
#include <cmath>
#include "isp_blc_dpc_nr.h"

static inline int reflect101(int idx, int limit) {
    if (idx < 0) return -idx;
    if (idx >= limit) return 2 * (limit - 1) - idx;
    return idx;
}

// Mo hinh Golden Reference 2D (tinh truc tiep tren mang anh, khong dung line buffer)
static void golden_blc_dpc_nr_5x5(
    const std::vector<uint16_t>& in_img,
    std::vector<uint16_t>& out_img,
    int W, int H,
    const IspConfig& cfg
) {
    std::vector<uint16_t> blc_img(W * H);
    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            int phase = ((r & 1) << 1) | (c & 1);
            int v = (int)(in_img[r * W + c] & 0x3FF) - (int)cfg.blc[phase];
            if (v < 0) v = 0;
            if (v > 1023) v = 1023;
            blc_img[r * W + c] = (uint16_t)v;
        }
    }

    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            uint16_t w[5][5];
            for (int kr = 0; kr < 5; ++kr) {
                int rr = reflect101(r + kr - 2, H);
                for (int kc = 0; kc < 5; ++kc) {
                    int cc = reflect101(c + kc - 2, W);
                    w[kr][kc] = blc_img[rr * W + cc];
                }
            }

            uint16_t center = w[2][2];
            uint16_t n[8] = {
                w[0][0], w[0][2], w[0][4],
                w[2][0],          w[2][4],
                w[4][0], w[4][2], w[4][4]
            };

            uint16_t n_min = 1023, n_max = 0;
            int sum8 = 0;
            for (int i = 0; i < 8; ++i) {
                if (n[i] < n_min) n_min = n[i];
                if (n[i] > n_max) n_max = n[i];
                sum8 += n[i];
            }

            uint16_t n_avg = (uint16_t)((sum8 + 4) >> 3);
            bool is_hot  = ((int)center > (int)n_max + (int)cfg.dpc_thresh);
            bool is_dead = ((int)center + (int)cfg.dpc_thresh < (int)n_min);
            uint16_t p_dpc = (cfg.enable_dpc && (is_hot || is_dead)) ? n_avg : center;

            uint16_t p_out = p_dpc;
            if (cfg.enable_nr && cfg.nr_strength > 0) {
                int acc = 0;
                for (int i = 0; i < 8; ++i) {
                    int diff = std::abs((int)n[i] - (int)p_dpc);
                    acc += (diff <= (int)cfg.nr_thresh) ? (int)n[i] : (int)p_dpc;
                }
                int p_smooth = (acc + 4) >> 3;
                int s = (cfg.nr_strength > 16) ? 16 : (int)cfg.nr_strength;
                p_out = (uint16_t)(((16 - s) * (int)p_dpc + s * p_smooth + 8) >> 4);
            }
            out_img[r * W + c] = p_out;
        }
    }
}

static int run_case(
    const char* name,
    const std::vector<uint16_t>& in_img,
    int W, int H,
    const IspConfig& cfg
) {
    hls::stream<axis16_t> s_in, s_out;
    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            axis16_t pkt;
            pkt.data = in_img[r * W + c];
            pkt.keep = 0x3;
            pkt.strb = 0x3;
            pkt.user = (r == 0 && c == 0) ? 1 : 0;
            pkt.last = (c == W - 1) ? 1 : 0;
            pkt.id = 0; pkt.dest = 0;
            s_in.write(pkt);
        }
    }

    uint8_t flags = (cfg.enable_dpc ? 1 : 0) | (cfg.enable_nr ? 2 : 0);
    isp_core(
        s_in, s_out, W, H,
        cfg.blc[0], cfg.blc[1], cfg.blc[2], cfg.blc[3],
        cfg.dpc_thresh, cfg.nr_thresh, cfg.nr_strength, flags
    );

    std::vector<uint16_t> golden(W * H);
    golden_blc_dpc_nr_5x5(in_img, golden, W, H, cfg);

    int mismatch = 0, proto_err = 0;
    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            axis16_t pkt = s_out.read();
            uint16_t dut = (uint16_t)pkt.data;
            uint16_t ref = golden[r * W + c];

            int exp_user = (r == 0 && c == 0) ? 1 : 0;
            int exp_last = (c == W - 1) ? 1 : 0;
            if ((int)pkt.user != exp_user || (int)pkt.last != exp_last) {
                proto_err++;
            }

            if (dut != ref) {
                if (mismatch < 5) {
                    std::cout << "  [MISMATCH] (" << r << "," << c << ") DUT=" << dut
                              << " REF=" << ref << "\n";
                }
                mismatch++;
            }
        }
    }

    std::cout << "[" << ((mismatch == 0 && proto_err == 0) ? "PASS" : "FAIL") << "] "
              << name << " | pixel_mismatch=" << mismatch
              << " | axis_proto_err=" << proto_err << "\n";
    return (mismatch == 0 && proto_err == 0) ? 0 : 1;
}

int main() {
    const int W = 64, H = 48;
    int fails = 0;

    IspConfig cfg;
    cfg.blc[0] = 64; cfg.blc[1] = 64; cfg.blc[2] = 64; cfg.blc[3] = 64;
    cfg.dpc_thresh  = 64;
    cfg.nr_thresh   = 32;
    cfg.nr_strength = 8; // 50% blend
    cfg.enable_dpc  = 1;
    cfg.enable_nr   = 1;

    // Case 1: Gradient + BLC + sat 0 (kiem tra tru muc den & phan xa 4 bien)
    std::vector<uint16_t> img1(W * H);
    for (int r = 0; r < H; ++r)
        for (int c = 0; c < W; ++c)
            img1[r * W + c] = (uint16_t)((r * 10 + c * 8) & 0x3FF);
    fails += run_case("Case 1: Gradient + BLC + 5x5 Border Reflection", img1, W, H, cfg);

    // Case 2: Hot/Dead pixels o ca tam anh lan 4 GOC & 4 MEP BIEN
    std::vector<uint16_t> img2(W * H, 400);
    img2[0 * W + 0]         = 1023; // Hot pixel ngay goc tren-trai (0,0)
    img2[0 * W + (W - 1)]   = 64;   // Dead pixel ngay goc tren-phai (0,W-1)
    img2[(H - 1) * W + 0]   = 1020; // Hot pixel ngay goc duoi-trai (H-1,0)
    img2[(H - 1) * W + W-1] = 70;   // Dead pixel ngay goc duoi-phai (H-1,W-1)
    img2[1 * W + 1]         = 1023; // Hot pixel sat bien (1,1)
    img2[(H/2) * W + (W/2)] = 1023; // Hot pixel trung tam
    img2[(H/2) * W + (W/2)+3] = 64; // Dead pixel trung tam
    fails += run_case("Case 2: DPC Hot/Dead at Center + Corners + Edges", img2, W, H, cfg);

    // Case 3: Canh sac net (nua trai=200, nua phai=800) + nhieu ngau nhien
    std::srand(42);
    std::vector<uint16_t> img3(W * H);
    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            int base = (c < W / 2) ? 200 : 800;
            int noise = (std::rand() % 21) - 10; // [-10, +10]
            img3[r * W + c] = (uint16_t)(base + noise);
        }
    }
    fails += run_case("Case 3: Sharp Edge + Random Noise (Sigma NR)", img3, W, H, cfg);

    // Case 4: Kich thuoc toi thieu 4x4 (stress-test chong lan phan xa 2 phia)
    std::vector<uint16_t> img4 = {
        100, 200, 300, 400,
        150, 999, 350, 450,
        200, 300,  64, 500,
        250, 350, 450, 550
    };
    fails += run_case("Case 4: Min-size 4x4 Overlap Reflection Stress Test", img4, 4, 4, cfg);

    if (fails == 0) {
        std::cout << "\nALL TESTS PASSED (100% bit-exact with Golden Reference)!\n";
        return 0;
    }
    std::cout << "\nTOTAL FAILED CASES: " << fails << "\n";
    return 1;
}