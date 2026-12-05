#version 450
#extension GL_EXT_fragment_shader_barycentric : require

layout(location = 0) pervertexEXT in vec2 vertex_uv[];
layout(location = 0) out vec4 color;

void main() {
    vec2 uv = vertex_uv[0] * gl_BaryCoordEXT.x
            + vertex_uv[1] * gl_BaryCoordEXT.y
            + vertex_uv[2] * gl_BaryCoordEXT.z;
    color = vec4(uv, gl_BaryCoordEXT.z, 1.0);
}
