// The TR-808 lane code compiled against the original double-precision 8W8
// headers (MD_8W8_REFERENCE_DIR), renamed so it links beside the float port.
#define w8 w8ref
#define dsp dspref
#include "w8_bd_circuit.h"
#include "w8_sd_circuit.h"
#include "w8_tom_circuit.h"
#include "w8_cp_circuit.h"
#include "w8_mt_circuit.h"
#include "w8_rs_circuit.h"
#include "w8_rim.h"
#include "w8_shape.h"
#undef w8
#undef dsp
#include <type_traits>
#include <variant>
#include <vector>
#include "core/tr808_lane_table.h"

namespace tr808ref {
using namespace md;
using namespace w8ref;
#include "core/tr808_lane.inc"
std::vector<float> render(int lane, const int (&pots)[TR8_ROLES], float note_offset, int velocity, unsigned frames) {
    Lane l(lane);
    l.trigger(pots, note_offset, velocity);
    std::vector<float> out(frames);
    l.render(out.data(), frames);
    return out;
}
} // namespace tr808ref
