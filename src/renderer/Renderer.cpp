//
// Created by Sohal03 on 26. 11. 5..
//

#include "renderer/Renderer.h"

#include <cstddef>
#include <ranges>
#include <stdexcept>

using namespace std;

void Renderer::upload(const Mesh& mesh) {
    if (meshBuffers.contains(&mesh))
        return;

    MeshBuffer buffer;

    glGenVertexArrays(1, &buffer.VAO);
    glGenBuffers(1, &buffer.VBO);
    glGenBuffers(1, &buffer.EBO);

    glBindVertexArray(buffer.VAO);

    glBindBuffer(GL_ARRAY_BUFFER, buffer.VBO);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(Vertex), mesh.vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer.EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(uint32_t), mesh.indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, texCoord)));

    glBindVertexArray(0);

    meshBuffers.emplace(&mesh, buffer);
}

void Renderer::draw(const Mesh& mesh, Material& materials, const Shader& shader) {
    if (!meshBuffers.contains(&mesh))
        upload(mesh);

    if (!materials.uploadTextures())
        throw runtime_error("Failed to upload material textures");

    shader.use();
    shader.setInt("texture_diffuse", 0);

    glBindVertexArray(meshBuffers.at(&mesh).VAO);

    for (const auto& [indexStart, indexCount, mtlName] : mesh.subMeshes) {
        const material& mat = materials.get(mtlName);
        if (mat.dissolve <= 0.0f) continue;

        if (mat.texture) {
            mat.texture->bind(0);
            shader.setBool("useTexture", true);
        } else {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, 0);
            shader.setBool("useTexture", false);
        }

        shader.setVec3("material.ambient", mat.ambient);
        shader.setVec3("material.diffuse", mat.diffuse);
        shader.setVec3("material.specular", mat.specular);
        shader.setVec3("material.emission", mat.emission);
        shader.setFloat("material.shininess", mat.shininess);
        shader.setFloat("material.dissolve", mat.dissolve);
        shader.setFloat("material.opticalDensity", mat.opticalDensity);
        shader.setInt("material.illumination", mat.illumination);

        const auto offset = static_cast<uintptr_t>(indexStart) * sizeof(uint32_t);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indexCount), GL_UNSIGNED_INT,
                       reinterpret_cast<const void*>(offset));
    }

    glBindVertexArray(0);
}

void Renderer::drawDepth(const Mesh& mesh) {
    upload(mesh);
    glBindVertexArray(meshBuffers.at(&mesh).VAO);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()),
                   GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

Renderer::~Renderer() {
    for (const auto& [VAO, VBO, EBO] : meshBuffers | views::values) {
        glDeleteVertexArrays(1, &VAO);
        glDeleteBuffers(1, &VBO);
        glDeleteBuffers(1, &EBO);
    }
}

void Renderer::beginScene() const {
    sceneFramebuffer.bind();

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);

    glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::endScene() const {
    sceneFramebuffer.unbind();
}

GLuint Renderer::getSceneColor() const {
    return sceneFramebuffer.getColorTexture();
}

GLuint Renderer::getSceneDepth() const {
    return sceneFramebuffer.getDepthTexture();
}