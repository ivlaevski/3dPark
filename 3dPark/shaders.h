#pragma once

const char* vertexShaderSrc = R"(
#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    vec4 worldPos = model * vec4(aPos, 1.0);
    FragPos = worldPos.xyz;

    // Correct normal transform
    Normal = mat3(transpose(inverse(model))) * aNormal;

    TexCoord = aTexCoord;
    gl_Position = projection * view * worldPos;
}
)";

const char* fragmentShaderSrc = R"(
#version 330 core

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

out vec4 FragColor;

uniform vec3 viewPos;

uniform vec3 globalAmbient;

uniform sampler2D tex;
uniform bool useTexture;
uniform vec3 color; // base tint

struct SpotLight {
    vec3 position;
    vec3 direction;

    float cutOff;      // cos(innerAngle)
    float outerCutOff; // cos(outerAngle)

    float constant;
    float linear;
    float quadratic;

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

uniform SpotLight spot;

void main()
{
    vec3 base = color;
    if (useTexture) {
        base *= texture(tex, TexCoord).rgb;
    }

    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(spot.position - FragPos);

    // Spotlight intensity (soft edges)
    float theta = dot(lightDir, normalize(-spot.direction));
    float epsilon = spot.cutOff - spot.outerCutOff;
    float intensity = clamp((theta - spot.outerCutOff) / max(epsilon, 0.0001), 0.0, 1.0);

    // Diffuse
    float diff = max(dot(norm, lightDir), 0.0);

    // Specular (Blinn-Phong)
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(norm, halfwayDir), 0.0), 64.0);

    // Attenuation
    float dist = length(spot.position - FragPos);
    float atten = 1.0 / (spot.constant + spot.linear * dist + spot.quadratic * dist * dist);

    // Global ambient (cold blue light)
    vec3 ambientGlobal = globalAmbient * base;

    // Spotlight contribution
    vec3 ambientSpot  = spot.ambient  * base;
    vec3 diffuse      = spot.diffuse  * diff * base;
    vec3 specular     = spot.specular * spec;

    vec3 spotResult =
        (ambientSpot + intensity * (diffuse + specular)) * atten;

    // Final color = global ambient + spotlight
    vec3 result = ambientGlobal + spotResult;

    FragColor = vec4(result, 1.0);

}
)";
