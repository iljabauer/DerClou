// Private to password.c. V6 follows the V5 participant records. Each group
// has a count, then sorted (index, byte) pairs or interleaved presence bits
// and bytes when the indices alone would cost at least one bit per object.
_Static_assert(MARKET_PEOPLE < 64 && MARKET_CARS < 32, "V6 counts");
enum { V6_BITS = V5_BITS + 11 + 9 * (MARKET_PEOPLE + MARKET_CARS) };
_Static_assert(5 * (PASSWORD_MAX - 2) >= V6_BITS, "V6 password buffer");

static int policeChanged(const Campaign *c)
{
    for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
        if (c->recognition[i] != marketPerson(MARKET_MATT + i)->knownToPolice) return 1;
    for (unsigned i = 0; i < MARKET_CARS; ++i)
        if (c->carStrike[i] != marketCar(MARKET_CAR + i)->strike) return 1;
    return 0;
}

static int overrides(Bits *b, const uint8_t *src, uint8_t *dst, unsigned size, unsigned width)
{
    unsigned count = 0;
    if (b->out)
        for (unsigned i = 0; i < size; ++i) count += src[i] != dst[i];
    count = field(b, count, width);
    if (count > size) return 0;
    unsigned dense = count * width >= size;
    unsigned used = 0;
    for (unsigned i = 0; i < size; ++i)
    {
        if (dense)
        {
            if (!field(b, src[i] != dst[i], 1)) continue;
        }
        else
        {
            if (used == count) break;
            if (b->out && src[i] == dst[i]) continue;
            unsigned index = field(b, i, width);
            if (index < i || index >= size) return 0;
            i = index;
        }
        unsigned value = field(b, src[i], 8);
        if (b->error || value == dst[i] || ++used > count) return 0;
        dst[i] = value;
    }
    return !b->error && used == count;
}

static int policeMemory(Bits *b, const Campaign *src, int optional)
{
    return overrides(b, src->recognition, stage.recognition, MARKET_PEOPLE, 6) &&
           overrides(b, src->carStrike, stage.carStrike, MARKET_CARS, 5) &&
           (optional || policeChanged(&stage));
}
