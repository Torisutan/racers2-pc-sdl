// How each camera of a world has moved since the last picture (sScreenMovement in ScreenRays.h).
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_scalar_block_layout : require
struct sMovement {
    mat4 toPicture;             // the camera of the last picture, from the world
    mat4 toBefore;              // from x, y and depth - 1 on this picture to the last one
    mat3 sky;                   // from x, y and 1 to x, y and w there, for what is endlessly far away
};
#if BOUND    // see scene.glsl
layout(set = 1, binding = 7, scalar) readonly buffer BoundMovements { sMovement all[]; } boundMovements;
#define Movements(address) boundMovements
#else
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Movements { sMovement all[]; };
#endif
