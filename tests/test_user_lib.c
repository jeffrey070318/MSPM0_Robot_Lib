#include <assert.h>
#include <math.h>

#include "user_lib.h"

int main(void)
{
    assert(UL_Clamp(5.0f, -2.0f, 3.0f) == 3.0f);
    assert(UL_Clamp(-5.0f, -2.0f, 3.0f) == -2.0f);
    assert(UL_Clamp(NAN, -1.0f, 1.0f) == 0.0f);

    assert(UL_Deadband(0.05f, 0.1f) == 0.0f);
    assert(UL_Deadband(-0.2f, 0.1f) == -0.2f);

    assert(fabsf(UL_Ramp(1.0f, 5.0f, 0.5f) - 1.5f) < 1e-5f);
    assert(fabsf(UL_Ramp(1.0f, 1.2f, 0.5f) - 1.2f) < 1e-5f);

    assert(fabsf(UL_WrapAngleDeg(190.0f) - (-170.0f)) < 1e-4f);
    assert(fabsf(UL_WrapAngleDeg(-190.0f) - 170.0f) < 1e-4f);
    assert(fabsf(UL_SmoothStep(0.5f) - 0.5f) < 1e-5f);

    const uint8_t bytes[4] = {0x01U, 0x02U, 0xFDU, 0x05U};
    assert(UL_ChecksumSum8(bytes, 4U) == 0x05U);
    return 0;
}
