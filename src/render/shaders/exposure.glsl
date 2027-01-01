// What exposure.comp leaves for finish.frag, a number for each camera. 0 = nothing was measured yet.
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_scalar_block_layout : require
#if BOUND    // see scene.glsl
layout(set = 1, binding = 8, scalar) buffer BoundExposures { float values[]; } boundExposures;
#define sExposures uvec2
#define Exposure(exposures, camera) boundExposures.values[camera]
#else
layout(buffer_reference, scalar) buffer sExposures { float values[]; };
#define Exposure(exposures, camera) exposures.values[camera]
#endif
