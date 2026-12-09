#include "event_detect.h"
#include "config.h"

void event_init(event_det_t *d) { d->active = false; }

float event_energy(const float *y, int n)
{
    float acc = 0.0f;
    for (int i = 0; i < n; i++) acc += y[i] * y[i];
    return acc / (float)n;
}

bool event_update(event_det_t *d, float energy, bool blocked)
{
    if (!d->active) {
        if (energy > EVENT_ENERGY_ON && !blocked) {
            d->active = true;
            return true;
        }
    } else if (energy < EVENT_ENERGY_OFF) {   /* histerese: so rearma abaixo de OFF */
        d->active = false;
    }
    return false;
}
