#ifndef ISP_TOP_H
#define ISP_TOP_H

#include <stdint.h>

#ifdef STANDALONE_CPP
#include <queue>
#include <cassert>

template <int D, int U, int TI, int TD>
struct ap_axiu {
    uint32_t data;
    uint32_t keep;
    uint32_t strb;
    uint32_t user;
    uint32_t last;
    uint32_t id;
    uint32_t dest;
};

namespace hls {
template <typename T>
class stream {
    std::queue<T> q_;
public:
    stream() = default;
    stream(const char*) {}
    void write(const T& v) { q_.push(v); }
    T read() {
        assert(!q_.empty());
        T v = q_.front();
        q_.pop();
        return v;
    }
    bool empty() const { return q_.empty(); }
};
} // namespace hls
#else
#include <hls_stream.h>
#include <ap_int.h>
#include <ap_axi_sdata.h>
#endif

static const int MAX_WIDTH  = 1920;
static const int MAX_HEIGHT = 1080;

// Input: RAW10 dong goi trong 16-bit (chuan MIPI CSI-2 RX 1 PPC)
typedef ap_axiu<16, 1, 1, 1> axis16_t;
// Output: RGB888 dong goi trong 24-bit [23:16]=B, [15:8]=G, [7:0]=R (chuan UG934)
typedef ap_axiu<24, 1, 1, 1> axis24_t;

struct RawPx {
    uint16_t data;
    uint8_t  user;
    uint8_t  last;
};

struct Rgb10Px {
    uint16_t r;
    uint16_t g;
    uint16_t b;
    uint8_t  user;
    uint8_t  last;
};

void isp_top(
    hls::stream<axis16_t>& s_axis,
    hls::stream<axis24_t>& m_axis,
    int width,
    int height,
    // BLC + DPC + NR
    uint16_t blc_r,
    uint16_t blc_gr,
    uint16_t blc_gb,
    uint16_t blc_b,
    uint16_t dpc_thresh,
    uint16_t nr_thresh,
    uint8_t  nr_strength,
    uint8_t  ctrl_flags,     // bit0: DPC, bit1: NR, bit2: WB, bit3: CCM, bit4: LUT
    // WB gains (Q4.12: 4096 = 1.0x)
    uint16_t wb_gain_r,
    uint16_t wb_gain_g,
    uint16_t wb_gain_b,
    // CCM 3x3 row-major (Q4.12 signed: 4096 = 1.0)
    const int16_t ccm[9],
    // Tone / Gamma LUT 10-bit -> 8-bit
    const uint8_t gamma_lut[1024],
    // ROI thong ke AWB/AE
    uint16_t roi_x0,
    uint16_t roi_y0,
    uint16_t roi_x1,
    uint16_t roi_y1,
    // Thanh ghi doc ket qua thong ke (AXI4-Lite Read)
    uint64_t* stat_sum_r,
    uint64_t* stat_sum_g,
    uint64_t* stat_sum_b,
    uint64_t* stat_sum_luma,
    uint32_t* stat_px_cnt
);

#endif // ISP_TOP_H