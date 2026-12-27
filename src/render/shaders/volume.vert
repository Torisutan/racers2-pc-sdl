#version 450
// Volumes of shadows: only where they are counts, there is no fragment shader.
layout(location = 0) in vec3 position;
layout(push_constant) uniform Values {
    mat4 transform;
};
invariant gl_Position;          // see flat.vert
void main()
{
    gl_Position = transform * vec4(position, 1.0);
}
