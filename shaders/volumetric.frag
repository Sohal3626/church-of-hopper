#version 410 core

in vec2 TexCoords;
out vec4 FragColor;

uniform sampler2D sceneDepth;

void main()
{
    float depth = texture(sceneDepth, TexCoords).r;
    FragColor = vec4(vec3(depth), 1.0);
}