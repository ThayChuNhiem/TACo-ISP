#include <iostream>
#include <vector>
#include <cmath>
#include "isp_top.h"

static void build_srgb_lut(uint8_t lut[1024]) {
    for (int i = 0; i < 1024; ++i) {
        double x = (double)i / 1023.0;
        double y = (x <= 0.0031308) ? (12.92 * x) : (1.055 * std::pow(x, 1.0 / 2.4) - 0.055);
        int v = (int)std::round(y * 255.0);
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        lut[i] = (uint8_t)v;
    }
}

int main() {
    const int W = 64, H = 48;
    std::vector<uint16_t> bayer(W * H);

    // Tao anh Bayer RGGB 4 vung mau: Do (trai-tren), Xanh la (phai-tren), Xanh duong (trai-duoi), Xam (phai-duoi)
    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            int phase = ((r & 1) << 1) | (c & 1);
            uint16_t R = 64, G = 64, B = 64;
            if (r < H / 2 && c < W / 2) {
                R = 664; G = 164; B = 164; // Do (sau BLC 64 -> R=600, G=100, B=100)
            } else if (r < H / 2 && c >= W / 2) {
                R = 164; G = 664; B = 164; // Xanh la
            } else if (r >= H / 2 && c < W / 2) {
                R = 164; G = 164; B = 664; // Xanh duong
            } else {
                R = 464; G = 464; B = 464; // Xam trung tinh (400)
            }
            if (phase == 0)      bayer[r * W + c] = R;
            else if (phase == 3) bayer[r * W + c] = B;
            else                 bayer[r * W + c] = G;
        }
    }

    // Chen 1 hot pixel giua vung Xam de kiem tra DPC
    bayer[(3 * H / 4) * W + (3 * W / 4)] = 1023;

    hls::stream<axis16_t> s_in;
    hls::stream<axis24_t> s_out;
    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            axis16_t pkt;
            pkt.data = bayer[r * W + c];
            pkt.keep = 0x3; pkt.strb = 0x3;
            pkt.user = (r == 0 && c == 0) ? 1 : 0;
            pkt.last = (c == W - 1) ? 1 : 0;
            pkt.id = 0; pkt.dest = 0;
            s_in.write(pkt);
        }
    }

    // WB gain = 1.0x (4096), CCM = don vi (4096 tren duong cheo)
    int16_t ccm_id[9] = {
        4096,    0,    0,
           0, 4096,    0,
           0,    0, 4096
    };
    uint8_t gamma_lut[1024];
    build_srgb_lut(gamma_lut);

    uint64_t sum_r = 0, sum_g = 0, sum_b = 0, sum_y = 0;
    uint32_t px_cnt = 0;

    // Bat tat ca 5 khoi: DPC(1) | NR(2) | WB(4) | CCM(8) | LUT(16) = 0x1F
    isp_top(
        s_in, s_out, W, H,
        64, 64, 64, 64,
        64, 32, 8, 0x1F,
        4096, 4096, 4096,
        ccm_id, gamma_lut,
        0, 0, W, H,
        &sum_r, &sum_g, &sum_b, &sum_y, &px_cnt
    );

    int proto_err = 0, color_err = 0;
    uint8_t exp_hi = gamma_lut[600]; // ~203
    uint8_t exp_lo = gamma_lut[100]; // ~88
    uint8_t exp_gr = gamma_lut[400]; // ~168

    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            axis24_t pkt = s_out.read();
            uint8_t r8 = (pkt.data) & 0xFF;
            uint8_t g8 = (pkt.data >> 8) & 0xFF;
            uint8_t b8 = (pkt.data >> 16) & 0xFF;

            int exp_user = (r == 0 && c == 0) ? 1 : 0;
            int exp_last = (c == W - 1) ? 1 : 0;
            if ((int)pkt.user != exp_user || (int)pkt.last != exp_last) proto_err++;

            // Kiem tra vung loi (cach bien ranh gioi 3 pixel)
            if (r >= 3 && r < H / 2 - 3 && c >= 3 && c < W / 2 - 3) {
                if (r8 != exp_hi || g8 != exp_lo || b8 != exp_lo) color_err++;
            } else if (r >= 3 && r < H / 2 - 3 && c >= W / 2 + 3 && c < W - 3) {
                if (r8 != exp_lo || g8 != exp_hi || b8 != exp_lo) color_err++;
            } else if (r >= H / 2 + 3 && r < H - 3 && c >= 3 && c < W / 2 - 3) {
                if (r8 != exp_lo || g8 != exp_lo || b8 != exp_hi) color_err++;
            } else if (r >= H / 2 + 3 && r < H - 3 && c >= W / 2 + 3 && c < W - 3) {
                if (r8 != exp_gr || g8 != exp_gr || b8 != exp_gr) color_err++;
            }
        }
    }

    std::cout << "Stats: px_cnt=" << px_cnt
              << " | sum_r=" << sum_r
              << " | sum_g=" << sum_g
              << " | sum_b=" << sum_b
              << " | sum_luma=" << sum_y << "\n";
    std::cout << "Check: proto_err=" << proto_err << " | color_err=" << color_err << "\n";

    if (proto_err == 0 && color_err == 0 && px_cnt == (uint32_t)(W * H)) {
        std::cout << "ALL ISP_TOP TESTS PASSED!\n";
        return 0;
    }
    return 1;
}