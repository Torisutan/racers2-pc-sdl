// What exposure.comp leaves for finish.frag, a number for each camera. 0 = nothing was measured yet.
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_scalar_block_layout : require
layout(buffer_reference, scalar) buffer sExposures { float values[]; };
