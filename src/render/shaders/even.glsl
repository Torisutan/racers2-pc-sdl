// Numbers by chance that are spread evenly over the picture and over time: neighbours get numbers far from each other, and so does a pixel from one path to the next. What is left of the noise
// is then fine, and smoothing takes it away. Pixels in the order of a Z take the points of a Sobol sequence (Ahmed, Wonka: "Screen-Space Blue-Noise Diffusion of Monte Carlo Sampling Error via
// Hierarchical Ordering of Pixels", 2020), in an order of its own for each `use`, or two uses would always go together.
uint Mix(uint v)
{
    v = (v ^ v >> 16) * 0x7feb352du;
    v = (v ^ v >> 15) * 0x846ca68bu;
    return v ^ v >> 16;
}

// Turns over each half, each quarter and so on by chance, the highest bit first (Laine, Karras 2011, with the numbers of Vegdahl)
uint Turn(uint v, uint seed)
{
    v ^= v * 0x3d20adeau;
    v += seed;
    v *= seed >> 16 | 1;
    v ^= v * 0x05526c56u;
    return v ^ v * 0x53a22864u;
}

uvec2 GetSobol(uint number)
{
    uint second = number ^ number >> 16;
    second ^= (second & 0xff00ff00u) >> 8;
    second ^= (second & 0xf0f0f0f0u) >> 4;
    second ^= (second & 0xccccccccu) >> 2;
    second ^= (second & 0xaaaaaaaau) >> 1;
    return bitfieldReverse(uvec2(number, second));
}

// The Z goes through the picture and through time: two paths of a pixel, then cubes of 2 x 2 pixels and 2 paths, then 4 x 4 and 4, and so on. So each of them has points that are spread evenly, and
// smoothing over both gets the most of it. Moving the same points on for each path is better for one path alone, but after two nothing is left of that. TURNS: after so many paths everything begins again in another order.
const uint TURNS = 256;
uint GetOrder(uvec2 pixel, uint path)
{
    uint order = 0;
    for (int i = 0; i < 8; i++)
        order |= (path >> i & 1 | (pixel.x >> i & 1) << 1 | (pixel.y >> i & 1) << 2) << 3 * i;
    for (int i = 0; i < 4; i++)
        order |= (pixel.x >> 8 + i & 1 | (pixel.y >> 8 + i & 1) << 1) << 24 + 2 * i;
    return order;
}

vec2 GetEven(uvec2 pixel, uint path, uint use)
{
    const uint seed = Mix((path / TURNS << 8 | use) + 1);
    const uvec2 place = GetSobol(bitfieldReverse(Turn(bitfieldReverse(GetOrder(pixel, path % TURNS)), seed)));
    return vec2(uvec2(Turn(place.x, Mix(seed + 1)), Turn(place.y, Mix(seed + 2))) >> 8) / 16777216.0;
}
