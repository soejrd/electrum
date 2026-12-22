/* md-controller addition, not part of 8W8: the single-precision math the
 * converted 8W8 headers call instead of libm on per-sample paths
 * (tools/vendor_8w8.py maps tanhf to w8_tanhf). */
#ifndef W8_FASTMATH_H
#define W8_FASTMATH_H

/* tanh by its [7/6] Pade approximant, clamped where it reaches +-1.
 * Max error ~1e-4 near the clamp, ~1e-6 for |x| < 3. */
static inline float w8_tanhf(const float _x)
{
    if(_x > 4.97f) return 1.0f;
    if(_x < -4.97f) return -1.0f;
    const float x2 = _x * _x;
    return _x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)))
              / (135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f)));
}
#endif
