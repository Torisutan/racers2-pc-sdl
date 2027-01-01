// Where a texture or a sampler is. With Vulkan all are in one large table, and a number says which. With -DBOUND=1 (Metal, see scene.glsl) those of a
// draw call are in fixed slots, which MetalObjects.mm fills: to choose by a number there made a picture up to ten times as slow on an Intel Iris Pro,
// and where the number changed within a draw call it gave wrong textures.
#if BOUND
#define SLOT(number, fixed) fixed
#define NUM_SAMPLERS 11
#else
#define SLOT(number, fixed) number
#define NUM_SAMPLERS 9
#endif
// For the world, textures: 0 to 3 of the material (its own, the second, its bumps; or the layers of the ground), 4 the map of shadows, 5 the pattern of ice, 6 how far away
// what is solid is, 7 how much light reaches it, 8 the picture before. Cubes: 0 the second of the material, 1 the sky. Samplers: 9 and 10 those of the material.
