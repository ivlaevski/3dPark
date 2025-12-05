// main.cpp
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <string>

#include "shaders.h"
#include <vector>
#include <cmath>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"



// === Window settings ===
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// === Camera globals ===
glm::vec3 cameraPos = glm::vec3(0.0f, 1.5f, 5.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);

float deltaTime = 0.0f;
float lastFrame = 0.0f;

// === Simple AABB for collision ===
struct AABB {
    glm::vec3 min;
    glm::vec3 max;
};

// === Ball state ===
glm::vec3 ballPos;
glm::vec3 ballVel;
float     ballRadius = 0.3f;
glm::mat4 ballRotation = glm::mat4(1.0f);

std::vector<AABB> colliders;

bool kickKeyPressedLastFrame = false;



// === Very small Shader helper ===
class Shader {
public:
    unsigned int ID;

    Shader(const char* vertexSrc, const char* fragmentSrc) {
        unsigned int vertex = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertex, 1, &vertexSrc, nullptr);
        glCompileShader(vertex);
        checkCompileErrors(vertex, "VERTEX");

        unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragment, 1, &fragmentSrc, nullptr);
        glCompileShader(fragment);
        checkCompileErrors(fragment, "FRAGMENT");

        ID = glCreateProgram();
        glAttachShader(ID, vertex);
        glAttachShader(ID, fragment);
        glLinkProgram(ID);
        checkCompileErrors(ID, "PROGRAM");

        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }

    void use() const {
        glUseProgram(ID);
    }

    void setMat4(const std::string& name, const glm::mat4& mat) const {
        glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, glm::value_ptr(mat));
    }

    void setVec3(const std::string& name, const glm::vec3& v) const {
        glUniform3fv(glGetUniformLocation(ID, name.c_str()), 1, glm::value_ptr(v));
    }

    void setInt(const std::string& name, int value) const {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), value);
    }

    void setBool(const std::string& name, bool value) const {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), value ? 1 : 0);
    }


private:
    static void checkCompileErrors(unsigned int shader, const std::string& type) {
        int success;
        char infoLog[1024];
        if (type != "PROGRAM") {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success) {
                glGetShaderInfoLog(shader, 1024, nullptr, infoLog);
                std::cerr << "ERROR::SHADER_COMPILATION_ERROR of type: " << type << "\n"
                    << infoLog << "\n";
            }
        }
        else {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success) {
                glGetProgramInfoLog(shader, 1024, nullptr, infoLog);
                std::cerr << "ERROR::PROGRAM_LINKING_ERROR of type: " << type << "\n"
                    << infoLog << "\n";
            }
        }
    }
};

// === Callbacks & input ===
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

//void processInput(GLFWwindow* window) {
//    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
//        glfwSetWindowShouldClose(window, true);
//
//    float cameraSpeed = 3.0f * deltaTime;
//    glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));
//
//    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) // forward
//        cameraPos += cameraSpeed * cameraFront;
//    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) // backward
//        cameraPos -= cameraSpeed * cameraFront;
//    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) // left
//        cameraPos -= right * cameraSpeed;
//    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) // right
//        cameraPos += right * cameraSpeed;
//}

void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    float cameraSpeed = 3.0f * deltaTime;
    glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) // forward
        cameraPos += cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) // backward
        cameraPos -= cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) // left
        cameraPos -= right * cameraSpeed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) // right
        cameraPos += right * cameraSpeed;

    // === Kick the ball with SPACE ===
    int spaceState = glfwGetKey(window, GLFW_KEY_SPACE);

    // detect key *press* (not hold): went from RELEASE to PRESS
    if (spaceState == GLFW_PRESS && !kickKeyPressedLastFrame) {
        // Check distance: only kick if camera is close to the ball
        float maxKickDistance = 12.0f; // meters
        glm::vec3 diff = ballPos - cameraPos;
        float dist = glm::length(diff);

        if (dist < maxKickDistance) {
            // Direction: camera forward, flattened on XZ so ball rolls on floor
            glm::vec3 dir = cameraFront;
            dir.y = 0.0f;
            if (glm::length(dir) < 0.0001f) {
                dir = glm::vec3(0.0f, 0.0f, -1.0f); // fallback
            }
            dir = glm::normalize(dir);

            float kickStrength = 6.0f; // tweak for stronger/weaker kick
            ballVel += dir * kickStrength;
        }
    }

    kickKeyPressedLastFrame = (spaceState == GLFW_PRESS);
}


// === Simple cube VAO/VBO/EBO creation ===
//void createCube(unsigned int& VAO, unsigned int& VBO, unsigned int& EBO) {
//    // 8 cube vertices, position only (no normals/UVs for now)
//    float vertices[] = {
//        // x, y, z
//        -0.5f, -0.5f, -0.5f, // 0
//         0.5f, -0.5f, -0.5f, // 1
//         0.5f,  0.5f, -0.5f, // 2
//        -0.5f,  0.5f, -0.5f, // 3
//        -0.5f, -0.5f,  0.5f, // 4
//         0.5f, -0.5f,  0.5f, // 5
//         0.5f,  0.5f,  0.5f, // 6
//        -0.5f,  0.5f,  0.5f  // 7
//    };
//
//    unsigned int indices[] = {
//        // back face
//        0, 1, 2,
//        2, 3, 0,
//        // front face
//        4, 5, 6,
//        6, 7, 4,
//        // left face
//        4, 0, 3,
//        3, 7, 4,
//        // right face
//        1, 5, 6,
//        6, 2, 1,
//        // bottom face
//        4, 5, 1,
//        1, 0, 4,
//        // top face
//        3, 2, 6,
//        6, 7, 3
//    };
//
//    glGenVertexArrays(1, &VAO);
//    glGenBuffers(1, &VBO);
//    glGenBuffers(1, &EBO);
//
//    glBindVertexArray(VAO);
//
//    glBindBuffer(GL_ARRAY_BUFFER, VBO);
//    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
//
//    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
//    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
//
//    // position attribute
//    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
//    glEnableVertexAttribArray(0);
//
//    glBindVertexArray(0);
//}
void createCube(unsigned int& VAO, unsigned int& VBO, unsigned int& EBO) {
    // position + texcoord (8 vertices)
    float vertices[] = {
        // x, y, z,   u, v
        -0.5f, -0.5f, -0.5f,  0.0f, 0.0f, // 0
         0.5f, -0.5f, -0.5f,  1.0f, 0.0f, // 1
         0.5f,  0.5f, -0.5f,  1.0f, 1.0f, // 2
        -0.5f,  0.5f, -0.5f,  0.0f, 1.0f, // 3

        -0.5f, -0.5f,  0.5f,  0.0f, 0.0f, // 4
         0.5f, -0.5f,  0.5f,  1.0f, 0.0f, // 5
         0.5f,  0.5f,  0.5f,  1.0f, 1.0f, // 6
        -0.5f,  0.5f,  0.5f,  0.0f, 1.0f  // 7
    };

    unsigned int indices[] = {
        // back
        0, 1, 2,  2, 3, 0,
        // front
        4, 5, 6,  6, 7, 4,
        // left
        4, 0, 3,  3, 7, 4,
        // right
        1, 5, 6,  6, 2, 1,
        // bottom
        4, 5, 1,  1, 0, 4,
        // top
        3, 2, 6,  6, 7, 3
    };

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    // position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // texcoord attribute
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}


// Draw one cube with a given model matrix
void drawCube(const Shader& shader, unsigned int VAO, const glm::mat4& model) {
    shader.setMat4("model", model);
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
}

// === Sphere mesh ===
//void createSphere(unsigned int& VAO, unsigned int& VBO, unsigned int& EBO, unsigned int& indexCount) {
//    const unsigned int X_SEGMENTS = 32;
//    const unsigned int Y_SEGMENTS = 16;
//
//    std::vector<float> vertices;
//    std::vector<unsigned int> indices;
//
//    for (unsigned int y = 0; y <= Y_SEGMENTS; ++y) {
//        for (unsigned int x = 0; x <= X_SEGMENTS; ++x) {
//            float xSegment = (float)x / (float)X_SEGMENTS;
//            float ySegment = (float)y / (float)Y_SEGMENTS;
//            float xPos = std::cos(xSegment * 2.0f * 3.1415926535f) * std::sin(ySegment * 3.1415926535f);
//            float yPos = std::cos(ySegment * 3.1415926535f);
//            float zPos = std::sin(xSegment * 2.0f * 3.1415926535f) * std::sin(ySegment * 3.1415926535f);
//
//            vertices.push_back(xPos); // position only
//            vertices.push_back(yPos);
//            vertices.push_back(zPos);
//        }
//    }
//
//    for (unsigned int y = 0; y < Y_SEGMENTS; ++y) {
//        for (unsigned int x = 0; x < X_SEGMENTS; ++x) {
//            unsigned int i0 = y * (X_SEGMENTS + 1) + x;
//            unsigned int i1 = (y + 1) * (X_SEGMENTS + 1) + x;
//            unsigned int i2 = (y + 1) * (X_SEGMENTS + 1) + x + 1;
//            unsigned int i3 = y * (X_SEGMENTS + 1) + x + 1;
//
//            indices.push_back(i0);
//            indices.push_back(i1);
//            indices.push_back(i2);
//
//            indices.push_back(i2);
//            indices.push_back(i3);
//            indices.push_back(i0);
//        }
//    }
//
//    indexCount = (unsigned int)indices.size();
//
//    glGenVertexArrays(1, &VAO);
//    glGenBuffers(1, &VBO);
//    glGenBuffers(1, &EBO);
//
//    glBindVertexArray(VAO);
//
//    glBindBuffer(GL_ARRAY_BUFFER, VBO);
//    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
//
//    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
//    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
//
//    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
//    glEnableVertexAttribArray(0);
//
//    glBindVertexArray(0);
//}
void createSphere(unsigned int& VAO, unsigned int& VBO, unsigned int& EBO, unsigned int& indexCount) {
    const unsigned int X_SEGMENTS = 32;
    const unsigned int Y_SEGMENTS = 16;

    std::vector<float> vertices;
    std::vector<unsigned int> indices;

    for (unsigned int y = 0; y <= Y_SEGMENTS; ++y) {
        for (unsigned int x = 0; x <= X_SEGMENTS; ++x) {
            float xSegment = (float)x / (float)X_SEGMENTS;
            float ySegment = (float)y / (float)Y_SEGMENTS;
            float xPos = std::cos(xSegment * 2.0f * 3.1415926535f) * std::sin(ySegment * 3.1415926535f);
            float yPos = std::cos(ySegment * 3.1415926535f);
            float zPos = std::sin(xSegment * 2.0f * 3.1415926535f) * std::sin(ySegment * 3.1415926535f);

            // position
            vertices.push_back(xPos);
            vertices.push_back(yPos);
            vertices.push_back(zPos);
            // texcoord (u, v)
            vertices.push_back(xSegment);
            vertices.push_back(ySegment);
        }
    }

    for (unsigned int y = 0; y < Y_SEGMENTS; ++y) {
        for (unsigned int x = 0; x < X_SEGMENTS; ++x) {
            unsigned int i0 = y * (X_SEGMENTS + 1) + x;
            unsigned int i1 = (y + 1) * (X_SEGMENTS + 1) + x;
            unsigned int i2 = (y + 1) * (X_SEGMENTS + 1) + x + 1;
            unsigned int i3 = y * (X_SEGMENTS + 1) + x + 1;

            indices.push_back(i0);
            indices.push_back(i1);
            indices.push_back(i2);

            indices.push_back(i2);
            indices.push_back(i3);
            indices.push_back(i0);
        }
    }

    indexCount = (unsigned int)indices.size();

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // position attrib
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // texcoord attrib
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}


void drawSphere(const Shader& shader, unsigned int VAO, unsigned int indexCount, const glm::mat4& model) {
    shader.setMat4("model", model);
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
}

// === Collision helpers ===
void handleSphereAABBCollision(glm::vec3& pos, glm::vec3& vel, float radius, const AABB& box) {
    // Closest point on AABB
    glm::vec3 closest = glm::clamp(pos, box.min, box.max);
    glm::vec3 diff = pos - closest;
    float dist2 = glm::dot(diff, diff);
    if (dist2 >= radius * radius) return;

    glm::vec3 n;
    float dist = std::sqrt(std::max(dist2, 0.00001f));
    if (dist > 0.0001f) {
        n = diff / dist;
    }
    else {
        // If we're inside/very close, pick normal from box center
        glm::vec3 center = (box.min + box.max) * 0.5f;
        glm::vec3 rel = pos - center;
        glm::vec3 absRel = glm::abs(rel);
        if (absRel.x > absRel.y && absRel.x > absRel.z)
            n = glm::vec3((rel.x >= 0.0f ? 1.0f : -1.0f), 0.0f, 0.0f);
        else if (absRel.y > absRel.z)
            n = glm::vec3(0.0f, (rel.y >= 0.0f ? 1.0f : -1.0f), 0.0f);
        else
            n = glm::vec3(0.0f, 0.0f, (rel.z >= 0.0f ? 1.0f : -1.0f));
    }

    // Push ball out
    float penetration = radius - dist;
    pos += n * penetration;

    // Reflect and damp velocity
    vel = glm::reflect(vel, n);
    vel *= 0.7f;
}

void updateBall(float dt) {
    if (dt <= 0.0f) return;

    // Integrate
    ballPos += ballVel * dt;

    // Collide with room boundaries (floor is roughly -5..5 in XZ)
    float halfSize = 5.0f - ballRadius;
    if (ballPos.x < -halfSize) {
        ballPos.x = -halfSize;
        ballVel.x = -ballVel.x;
        ballVel *= 0.8f;
    }
    if (ballPos.x > halfSize) {
        ballPos.x = halfSize;
        ballVel.x = -ballVel.x;
        ballVel *= 0.8f;
    }
    if (ballPos.z < -halfSize) {
        ballPos.z = -halfSize;
        ballVel.z = -ballVel.z;
        ballVel *= 0.8f;
    }
    if (ballPos.z > halfSize) {
        ballPos.z = halfSize;
        ballVel.z = -ballVel.z;
        ballVel *= 0.8f;
    }

    // Collide with objects (chair, lamp, tree, cat...)
    for (const auto& box : colliders) {
        handleSphereAABBCollision(ballPos, ballVel, ballRadius, box);
    }

    // Friction: slowly reduce speed
    float speed = glm::length(ballVel);
    if (speed > 0.01f) {
        float friction = 0.4f;
        float newSpeed = std::max(0.0f, speed - friction * dt);
        ballVel *= (newSpeed / speed);
    }
    else {
        ballVel = glm::vec3(0.0f);
    }

    // Update rolling rotation
    speed = glm::length(ballVel);
    if (speed > 0.0001f) {
        float distance = speed * dt;
        float angle = distance / ballRadius; // rad
        glm::vec3 dir = glm::normalize(ballVel);
        glm::vec3 axis = glm::normalize(glm::cross(dir, glm::vec3(0.0f, 1.0f, 0.0f)));
        if (glm::length(axis) > 0.0001f) {
            glm::mat4 rot = glm::rotate(glm::mat4(1.0f), angle, axis);
            ballRotation = rot * ballRotation;
        }
    }
}

unsigned int loadTexture(const char* path, bool flipVertical = true) {
    unsigned int textureID;
    glGenTextures(1, &textureID);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(flipVertical ? 1 : 0);
    unsigned char* data = stbi_load(path, &width, &height, &nrChannels, 0);
    if (data) {
        GLenum format = GL_RGB;
        if (nrChannels == 1)      format = GL_RED;
        else if (nrChannels == 3) format = GL_RGB;
        else if (nrChannels == 4) format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format,
            GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    else {
        std::cerr << "Failed to load texture: " << path << "\n";
    }
    stbi_image_free(data);
    return textureID;
}



// === Shaders source (see bottom for full GLSL) ===
//extern const char* vertexShaderSrc;
//extern const char* fragmentShaderSrc;

int main() {
    // --- Init GLFW ---
    if (!glfwInit()) {
        std::cerr << "Failed to init GLFW\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);  // OpenGL 3.3 core
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); // MacOS
#endif

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "OpenGL 3D Scene", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    // --- Init GLAD ---
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD\n";
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    // --- Create shader program ---
    Shader shader(vertexShaderSrc, fragmentShaderSrc);

    // --- Cube VAO/VBO/EBO ---
    unsigned int cubeVAO, cubeVBO, cubeEBO;
    createCube(cubeVAO, cubeVBO, cubeEBO);

    // --- Cube VAO/VBO/EBO ---
    //unsigned int cubeVAO, cubeVBO, cubeEBO;
    //createCube(cubeVAO, cubeVBO, cubeEBO);

    // --- Sphere for the ball ---
    unsigned int sphereVAO, sphereVBO, sphereEBO;
    unsigned int sphereIndexCount = 0;
    createSphere(sphereVAO, sphereVBO, sphereEBO, sphereIndexCount);

    // Ball starting above the floor (floor top ≈ -0.5)
    float floorY = -0.5f;
    ballPos = glm::vec3(0.0f, floorY + ballRadius, 3.0f);
    ballVel = glm::vec3(-2.0f, 0.0f, -1.5f); // some initial motion

    // Approximate colliders for the assembled objects
    colliders.clear();
    // Chair around (-1, 0, 0)
    colliders.push_back({ glm::vec3(-1.6f, -0.7f, -0.6f), glm::vec3(-0.4f, 1.6f, 0.6f) });
    // Lamp around (1, 0, 0)
    colliders.push_back({ glm::vec3(0.7f, -0.6f, -0.4f), glm::vec3(1.3f, 1.5f, 0.4f) });
    // Tree around (3, 0, -2)
    colliders.push_back({ glm::vec3(2.0f, -0.6f, -3.0f), glm::vec3(4.0f, 3.0f, -1.0f) });
    // Cat statue around (0, 0, 2.5)
    colliders.push_back({ glm::vec3(-0.4f, -0.2f, 2.1f), glm::vec3(0.4f, 1.3f, 2.9f) });

    // --- Load textures ---
    unsigned int texFloor = loadTexture("floor.jpg");
    unsigned int texWood = loadTexture("wood.jpg");
    unsigned int texMetal = loadTexture("metal.jpg");
    unsigned int texBall = loadTexture("ball.png");
    unsigned int texLeaf = loadTexture("leaf.jpg");
    unsigned int texCat = loadTexture("cat.jpg");

    //shader.use();
    //shader.setInt("tex", 0); // sampler uses texture unit 0

    // Render loop
    while (!glfwWindowShouldClose(window)) {
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        updateBall(deltaTime);

        processInput(window);

        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader.use();

        // --- View / Projection ---
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glm::mat4 projection = glm::perspective(
            glm::radians(45.0f),
            (float)SCR_WIDTH / (float)SCR_HEIGHT,
            0.1f,
            100.0f
        );
        shader.setMat4("view", view);
        shader.setMat4("projection", projection);

        // Simple constant color from CPU (you can vary per object)
        shader.setVec3("color", glm::vec3(0.8f, 0.8f, 0.8f));

        // === FLOOR ===
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texFloor);
        shader.setBool("useTexture", true);
        shader.setVec3("color", glm::vec3(1.0f)); // keep color white to show texture

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, -0.55f, 0.0f));
        model = glm::scale(model, glm::vec3(10.0f, 0.1f, 10.0f));
        drawCube(shader, cubeVAO, model);

        // === CHAIR ===
        glBindTexture(GL_TEXTURE_2D, texWood);
        shader.setBool("useTexture", true);
        shader.setVec3("color", glm::vec3(1.0f));

        // Seat
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.0f, 0.0f, 0.0f));
        model = glm::scale(model, glm::vec3(1.0f, 0.2f, 1.0f));
        drawCube(shader, cubeVAO, model);

        // Backrest
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.0f, 0.6f, -0.4f));
        model = glm::scale(model, glm::vec3(1.0f, 1.0f, 0.2f));
        drawCube(shader, cubeVAO, model);

        // Legs
        glm::vec3 legOffsets[] = {
            glm::vec3(-1.4f, -0.6f, -0.4f),
            glm::vec3(-0.6f, -0.6f, -0.4f),
            glm::vec3(-1.4f, -0.6f,  0.4f),
            glm::vec3(-0.6f, -0.6f,  0.4f)
        };
        for (auto& off : legOffsets) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, off);
            model = glm::scale(model, glm::vec3(0.1f, 0.8f, 0.1f));
            drawCube(shader, cubeVAO, model);
        }


        // === LAMP (also composed of cubes) ===
        glBindTexture(GL_TEXTURE_2D, texMetal);
        shader.setBool("useTexture", true);
        shader.setVec3("color", glm::vec3(1.0f));
        // Base
        //shader.setVec3("color", glm::vec3(0.5f, 0.5f, 0.5f));
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(1.0f, -0.4f, 0.0f));
        model = glm::scale(model, glm::vec3(0.6f, 0.1f, 0.6f));
        drawCube(shader, cubeVAO, model);

        // Pole
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(1.0f, 0.3f, 0.0f));
        model = glm::scale(model, glm::vec3(0.1f, 1.4f, 0.1f));
        drawCube(shader, cubeVAO, model);

        // Lamp head
        shader.setVec3("color", glm::vec3(1.0f, 1.0f, 0.4f)); // a bit “emissive”
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(1.0f, 1.2f, 0.0f));
        model = glm::scale(model, glm::vec3(0.5f, 0.3f, 0.5f));
        drawCube(shader, cubeVAO, model);

        // === TREE ===
        // Trunk – maybe wood texture or flat color
        glBindTexture(GL_TEXTURE_2D, texWood);
        shader.setBool("useTexture", true);
        shader.setVec3("color", glm::vec3(1.0f));
        // Trunk
        //shader.setVec3("color", glm::vec3(0.4f, 0.25f, 0.1f)); // brown
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(3.0f, 0.0f, -2.0f)); // position of trunk base
        model = glm::scale(model, glm::vec3(0.3f, 2.0f, 0.3f));
        drawCube(shader, cubeVAO, model);

        glBindTexture(GL_TEXTURE_2D, texLeaf);
        shader.setBool("useTexture", true);
        shader.setVec3("color", glm::vec3(1.0f));

        // Foliage - middle chunk
        //shader.setVec3("color", glm::vec3(0.1f, 0.6f, 0.1f)); // green
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(3.0f, 1.6f, -2.0f));
        model = glm::scale(model, glm::vec3(1.4f, 1.0f, 1.4f));
        drawCube(shader, cubeVAO, model);

        // Foliage - top chunk
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(3.0f, 2.3f, -2.0f));
        model = glm::scale(model, glm::vec3(1.0f, 0.8f, 1.0f));
        drawCube(shader, cubeVAO, model);

        // Foliage - lower ring (a bit wider)
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(3.0f, 1.0f, -2.0f));
        model = glm::scale(model, glm::vec3(1.8f, 0.8f, 1.8f));
        drawCube(shader, cubeVAO, model);



        // === CAT STATUE ===
        //shader.setVec3("color", glm::vec3(0.7f, 0.7f, 0.75f)); // stone/metal look
        //shader.setBool("useTexture", false); // no texture, solid material
        //shader.setVec3("color", glm::vec3(0.7f, 0.7f, 0.75f));
        glBindTexture(GL_TEXTURE_2D, texCat);
        shader.setBool("useTexture", true);
        shader.setVec3("color", glm::vec3(1.0f));

        // Body
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, 0.0f, 2.5f)); // base position
        model = glm::scale(model, glm::vec3(0.5f, 0.6f, 0.3f));
        drawCube(shader, cubeVAO, model);

        // Chest / upper body
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, 0.4f, 2.5f));
        model = glm::scale(model, glm::vec3(0.4f, 0.5f, 0.25f));
        drawCube(shader, cubeVAO, model);

        // Head
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, 0.9f, 2.5f));
        model = glm::scale(model, glm::vec3(0.3f, 0.3f, 0.3f));
        drawCube(shader, cubeVAO, model);

        // Left ear
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-0.1f, 1.1f, 2.5f));
        model = glm::scale(model, glm::vec3(0.1f, 0.15f, 0.1f));
        drawCube(shader, cubeVAO, model);

        // Right ear
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.1f, 1.1f, 2.5f));
        model = glm::scale(model, glm::vec3(0.1f, 0.15f, 0.1f));
        drawCube(shader, cubeVAO, model);

        // Tail (curving up slightly behind)
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-0.25f, 0.2f, 2.5f));
        model = glm::scale(model, glm::vec3(0.1f, 0.7f, 0.1f));
        drawCube(shader, cubeVAO, model);

        // === BALL ===
        glBindTexture(GL_TEXTURE_3D, texBall);
        shader.setBool("useTexture", true);
        shader.setVec3("color", glm::vec3(1.0f));
        //shader.setVec3("color", glm::vec3(0.9f, 0.1f, 0.1f)); // red ball
        glm::mat4 modelBall = glm::mat4(1.0f);
        modelBall = glm::translate(modelBall, ballPos);
        modelBall = modelBall * ballRotation; // rolling orientation
        modelBall = glm::scale(modelBall, glm::vec3(ballRadius));
        drawSphere(shader, sphereVAO, sphereIndexCount, modelBall);


        // Swap
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    glDeleteVertexArrays(1, &cubeVAO);
    glDeleteBuffers(1, &cubeVBO);
    glDeleteBuffers(1, &cubeEBO);

//    glDeleteVertexArrays(1, &sphereVAO);
//    glDeleteBuffers(1, &sphereVBO);
//    glDeleteBuffers(1, &sphereEBO);


    glfwTerminate();
    return 0;
}
