// What Boo can wear. The fitting is done by make_wardrobe.py; this only puts it on.
#pragma once
#include "sprites.h"
#include <string>

struct Accessory {
    const char *file, *name;
    int slot;                                  // 0 neck, 1 eyes, 2 head: one of each at a time
    std::vector<uint32_t> fitted[4];           // for idle, nudge, twirl and sleep, on top of the body
};

const std::vector<Accessory> &wardrobe();

/// The four strips with clothes on.
class Clothes {
public:
    void wear(const std::vector<const Accessory *> &worn);
    const Strip &on(const Strip &bare) const;
private:
    Strip dressed[4];
    bool any = false;
};
