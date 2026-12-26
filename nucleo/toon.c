#include "toon.h"

/* normalize(-0.45, 0.80, 0.40) */
float TOON_SOL[3] = {-0.45f / 1.0012f, 0.80f / 1.0012f, 0.40f / 1.0012f};
const float TOON_MEDIO_PERSONAJE[3] = {0.88f, 0.82f, 0.86f};
const float TOON_MEDIO_PROP[3] = {0.98f, 0.96f, 0.97f};

static const float SOMBRA[3] = {0.55f, 0.53f, 0.76f};
static const float LUZ[3] = {1.12f, 1.04f, 0.92f};
#define U1 0.12f
#define U2 0.45f
#define SUAVE 0.015f

static float smooth(float a, float b, float x)
{
    float t = (x - a) / (b - a);
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3 - 2 * t);
}

static void bandas(float l, const float sombra[3], const float medio[3], const float luz[3], float out[3])
{
    if (l < 0)
        l = 0;
    if (l > 1)
        l = 1;
    float a = smooth(U1 - SUAVE, U1 + SUAVE, l);
    float b = smooth(U2 - SUAVE, U2 + SUAVE, l);
    for (int i = 0; i < 3; i++) {
        float m = sombra[i] + (medio[i] - sombra[i]) * a;
        out[i] = m + (luz[i] - m) * b;
    }
}

void toon_banda(float l, const float medio[3], float out[3])
{
    bandas(l, SOMBRA, medio, LUZ, out);
}

void toon_banda_blender(float l, float out[3])
{
    /* (0.52 0.50 0.72), (0.86 0.80 0.84) y (1.18 1.08 0.92) elevados a 1/2.2 */
    static const float sombra[3] = {0.743f, 0.730f, 0.861f};
    static const float medio[3] = {0.934f, 0.904f, 0.924f};
    static const float luz[3] = {1.078f, 1.036f, 0.963f};
    bandas(l, sombra, medio, luz, out);
}
