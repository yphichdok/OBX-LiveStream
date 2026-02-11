// SceneCompositor Shaders

// Vertex Shader
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;

out vec2 TexCoord;
uniform mat4 projection;
uniform mat4 model;

void main() {
    gl_Position = projection * model * vec4(aPos, 1.0);
    TexCoord = aTexCoord;
}

// Fragment Shader
#version 330 core
out vec4 FragColor;
in vec2 TexCoord;

uniform sampler2D sourceTexture;
uniform float opacity;

void main() {
    vec4 texColor = texture(sourceTexture, TexCoord);
    FragColor = vec4(texColor.rgb, texColor.a * opacity);
}
