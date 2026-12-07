#ifndef ISP_BLC_DPC_NR_H
#define ISP_BLC_DPC_NR_H

#include <stdint.h>

#ifdef STANDALONE_CPP
// Lop tuong thich de bien dich & test nhanh bang g++ khi chua cai Vitis HLS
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

// RAW10 dong goi trong TDATA 16-bit (chuan MIPI CSI-2 RX 1 PPC)
typedef ap_axiu<16, 1, 1, 1> axis16_t;

struct IspConfig {
    uint16_t blc[4];      // Black level cho 4 pha Bayer: [0]=R, [1]=Gr, [2]=Gb, [3]=B
    uint16_t dpc_thresh;  // Nguong phat hien hot/dead pixel (vd: 64)
    uint16_t nr_thresh;   // Nguong giu canh Sigma NR (vd: 32)
    uint8_t  nr_strength; // Cuong do NR: 0 (tat) .. 16 (toi da)
    uint8_t  enable_dpc;  // 1: bat DPC, 0: bypass
    uint8_t  enable_nr;   // 1: bat NR,  0: bypass
};

void stage_blc_dpc_nr_5x5(
    hls::stream<axis16_t>& s_axis,
    hls::stream<axis16_t>& m_axis,
    int width,
    int height,
    const IspConfig& cfg
);

// Top-level IP cho Vitis HLS (AXI4-Stream + AXI4-Lite)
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
    uint8_t  ctrl_flags // bit0: enable_dpc, bit1: enable_nr
);

#endif // ISP_BLC_DPC_NR_H