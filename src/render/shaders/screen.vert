#version 460
// One triangle over the whole image.
void main()
{
    gl_Position = vec4(float(gl_VertexIndex / 2) * 4.0 - 1.0, float(gl_VertexIndex % 2) * 4.0 - 1.0, 0.0, 1.0);
}
