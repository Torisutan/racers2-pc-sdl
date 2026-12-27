#version 450
// Vertices that have their final colour. The matrix is that of row vectors, so its rows are the columns here.
layout(location = 0) in vec4 position;
layout(location = 1) in vec4 vertexColour;      // blue, green, red, alpha
layout(location = 2) in vec2 vertexPlace;
layout(push_constant) uniform Values {
    mat4 transform;
};
layout(location = 0) out vec4 shade;
layout(location = 1) out vec2 place;
invariant gl_Position;          // the same depth as in the other shaders: volumes of shadows begin on the models that throw them
void main()
{
    shade = vertexColour.bgra;
    place = vertexPlace;
    gl_Position = transform * position;
}
