#include "wardrobe.h"
#include "wardrobe_data.h"

static const Strip *const bare[4] = {&Sprites::idle, &Sprites::nudge, &Sprites::twirl, &Sprites::sleep};

template <size_t P, size_t R>
static std::vector<uint32_t> unroll(const uint32_t (&palette)[P], const uint16_t (&runs)[R]) {
    std::vector<uint32_t> out;
    for (size_t i = 0; i < R; i += 2) out.insert(out.end(), runs[i], palette[runs[i + 1]]);
    return out;
}

const std::vector<Accessory> &wardrobe() {
#define ITEM(file, name, slot) {#file, name, slot, {unroll(file##_idle_pal, file##_idle_runs), unroll(file##_nudge_pal, file##_nudge_runs), \
                                                    unroll(file##_twirl_pal, file##_twirl_runs), unroll(file##_sleep_pal, file##_sleep_runs)}},
    static const std::vector<Accessory> all{WARDROBE(ITEM)};
    return all;
#undef ITEM
}

void Clothes::wear(const std::vector<const Accessory *> &worn) {
    any = !worn.empty();
    for (int s = 0; s < 4; s++) {
        dressed[s] = any ? *bare[s] : Strip{};
        for (int slot = 0; slot < 3; slot++)
            for (auto *a : worn)
                if (a->slot == slot)
                    for (size_t i = 0; i < a->fitted[s].size(); i++)
                        if (uint32_t p = a->fitted[s][i]) dressed[s].pixels[i] = p == 1 ? 0 : p;     // 1 hides the body
    }
}

const Strip &Clothes::on(const Strip &strip) const {
    if (any) for (int s = 0; s < 4; s++) if (bare[s] == &strip) return dressed[s];
    return strip;
}
