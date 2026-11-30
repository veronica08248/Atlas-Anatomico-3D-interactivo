#ifndef MODEL_H
#define MODEL_H

#include <glad/glad.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "Mesh.h"
#include "Shaders.h"

#include <string>
#include <cstring>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <vector>
#include <algorithm>
using namespace std;

unsigned int TextureFromFile(const char *path, const string &directory, bool gamma = false);

// NUEVO: información que viene dentro del .glb (Custom Properties de Blender -> "extras" del nodo)
struct MeshExtras {
    string organo, sistema, info;
    int seleccionable = 1;
    bool tieneInfo = false;      // false si el archivo no trae extras (p. ej. .obj)
};

class Model
{
public:
    // model data
    vector<Texture> textures_loaded;
    vector<Mesh>    meshes;
    vector<string>  meshNames;   // NUEVO: nombre del objeto de Blender de cada malla (mismo índice que meshes)
    vector<MeshExtras> meshExtras; // NUEVO: info del órgano leída del .glb (mismo índice que meshes)
    string directory;
    bool gammaCorrection;

    // constructor, expects a filepath to a 3D model.
    Model(string const &path, bool gamma = false) : gammaCorrection(gamma)
    {
        loadModel(path);
    }

    // draws the model, and thus all its meshes
    // NUEVO: primero las mallas opacas (organos, esqueleto, pelo...) y al final
    // las transparentes (el cuerpo), sin escribir en el depth buffer para que
    // no tapen lo que hay adentro.
    void Draw(Shader &shader)
    {
        for(unsigned int i = 0; i < meshes.size(); i++)
            if(!meshes[i].isTransparent())
                meshes[i].Draw(shader);

        glDepthMask(GL_FALSE);
        for(unsigned int i = 0; i < meshes.size(); i++)
            if(meshes[i].isTransparent())
                meshes[i].Draw(shader);
        glDepthMask(GL_TRUE);
    }

private:
    void loadModel(string const &path)
    {
        Assimp::Importer importer;
        const aiScene* scene = importer.ReadFile(path, aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_FlipUVs | aiProcess_CalcTangentSpace);
        if(!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
        {
            cout << "ERROR::ASSIMP:: " << importer.GetErrorString() << endl;
            return;
        }
        directory = path.substr(0, path.find_last_of('/'));

        processNode(scene->mRootNode, scene);
        cout << "Modelo cargado: " << meshes.size() << " mallas" << endl;
    }

    // NUEVO: guarda el nombre de cada malla y acumula la transformación de los nodos
    // (con .obj no cambia nada; con .glb/.fbx sin esto los órganos saldrían fuera de lugar)
    void processNode(aiNode *node, const aiScene *scene, aiMatrix4x4 parent = aiMatrix4x4())
    {
        aiMatrix4x4 global = parent * node->mTransformation;
        MeshExtras extras = leerExtras(node);
        for(unsigned int i = 0; i < node->mNumMeshes; i++)
        {
            aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
            meshes.push_back(processMesh(mesh, scene, global));
            meshNames.push_back(node->mName.C_Str());
            meshExtras.push_back(extras);
        }
        for(unsigned int i = 0; i < node->mNumChildren; i++)
        {
            processNode(node->mChildren[i], scene, global);
        }
    }

    // NUEVO: lee "organo", "sistema", "info" y "seleccionable" de los metadatos del nodo.
    // Assimp (5.1 o más nuevo) pone ahí los "extras" del glTF.
    static MeshExtras leerExtras(const aiNode* node)
    {
        MeshExtras e;
        const aiMetadata* md = node->mMetaData;
        if (!md) return e;

        aiString s;
        if (md->Get(std::string("organo"), s))  { e.organo  = s.C_Str(); e.tieneInfo = true; }
        if (md->Get(std::string("sistema"), s)) { e.sistema = s.C_Str(); }
        if (md->Get(std::string("info"), s))    { e.info    = s.C_Str(); }

        // el número puede venir como int, int64, float o double según la versión
        int32_t i32; int64_t i64; double d; float f;
        if      (md->Get(std::string("seleccionable"), i32)) e.seleccionable = (int)i32;
        else if (md->Get(std::string("seleccionable"), i64)) e.seleccionable = (int)i64;
        else if (md->Get(std::string("seleccionable"), d))   e.seleccionable = (int)d;
        else if (md->Get(std::string("seleccionable"), f))   e.seleccionable = (int)f;
        return e;
    }

    Mesh processMesh(aiMesh *mesh, const aiScene *scene, const aiMatrix4x4& t)
    {
        aiMatrix3x3 tn(t);               // NUEVO: matriz para transformar normales
        tn.Inverse().Transpose();

        vector<Vertex> vertices;
        vector<unsigned int> indices;
        vector<Texture> textures;

        for(unsigned int i = 0; i < mesh->mNumVertices; i++)
        {
            Vertex vertex{}; // {} inicializa todo en cero (tangentes, huesos, etc.)
            glm::vec3 vector;
            // positions
            aiVector3D p = t * mesh->mVertices[i];          // NUEVO
            vector.x = p.x;
            vector.y = p.y;
            vector.z = p.z;
            vertex.Position = vector;
            // normals
            if (mesh->HasNormals())
            {
                aiVector3D n = tn * mesh->mNormals[i];       // NUEVO
                n.Normalize();
                vector.x = n.x;
                vector.y = n.y;
                vector.z = n.z;
                vertex.Normal = vector;
            }
            // texture coordinates
            if(mesh->mTextureCoords[0])
            {
                glm::vec2 vec;
                vec.x = mesh->mTextureCoords[0][i].x;
                vec.y = mesh->mTextureCoords[0][i].y;
                vertex.TexCoords = vec;
                if(mesh->mTangents && mesh->mBitangents)
                {
                    vector.x = mesh->mTangents[i].x;
                    vector.y = mesh->mTangents[i].y;
                    vector.z = mesh->mTangents[i].z;
                    vertex.Tangent = vector;
                    vector.x = mesh->mBitangents[i].x;
                    vector.y = mesh->mBitangents[i].y;
                    vector.z = mesh->mBitangents[i].z;
                    vertex.Bitangent = vector;
                }
            }
            else
                vertex.TexCoords = glm::vec2(0.0f, 0.0f);

            vertices.push_back(vertex);
        }
        for(unsigned int i = 0; i < mesh->mNumFaces; i++)
        {
            aiFace face = mesh->mFaces[i];
            for(unsigned int j = 0; j < face.mNumIndices; j++)
                indices.push_back(face.mIndices[j]);
        }

        // process materials
        aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];

        // 1. diffuse maps
        vector<Texture> diffuseMaps = loadMaterialTextures(material, aiTextureType_DIFFUSE, "texture_diffuse");
        textures.insert(textures.end(), diffuseMaps.begin(), diffuseMaps.end());
        // 2. specular maps
        vector<Texture> specularMaps = loadMaterialTextures(material, aiTextureType_SPECULAR, "texture_specular");
        textures.insert(textures.end(), specularMaps.begin(), specularMaps.end());
        // 3. normal maps
        std::vector<Texture> normalMaps = loadMaterialTextures(material, aiTextureType_HEIGHT, "texture_normal");
        textures.insert(textures.end(), normalMaps.begin(), normalMaps.end());
        // 4. height maps
        std::vector<Texture> heightMaps = loadMaterialTextures(material, aiTextureType_AMBIENT, "texture_height");
        textures.insert(textures.end(), heightMaps.begin(), heightMaps.end());

        // NUEVO: leer color difuso (Kd) y opacidad (d) del .mtl
        aiColor4D color(1.0f, 1.0f, 1.0f, 1.0f);
        aiGetMaterialColor(material, AI_MATKEY_COLOR_DIFFUSE, &color);
        float opacity = 1.0f;
        aiGetMaterialFloat(material, AI_MATKEY_OPACITY, &opacity);

        aiString matName;
        material->Get(AI_MATKEY_NAME, matName);
        cout << "  Material '" << matName.C_Str() << "' Kd=("
             << color.r << ", " << color.g << ", " << color.b
             << ") d=" << opacity << " texturas=" << textures.size() << endl;

        Mesh result(vertices, indices, textures);
        // con .glb la transparencia viene en el alfa del color base
        result.diffuseColor = glm::vec4(color.r, color.g, color.b, std::min(color.a, opacity));
        return result;
    }

    vector<Texture> loadMaterialTextures(aiMaterial *mat, aiTextureType type, string typeName)
    {
        vector<Texture> textures;
        for(unsigned int i = 0; i < mat->GetTextureCount(type); i++)
        {
            aiString str;
            mat->GetTexture(type, i, &str);
            bool skip = false;
            for(unsigned int j = 0; j < textures_loaded.size(); j++)
            {
                if(std::strcmp(textures_loaded[j].path.data(), str.C_Str()) == 0)
                {
                    textures.push_back(textures_loaded[j]);
                    skip = true;
                    break;
                }
            }
            if(!skip)
            {
                Texture texture;
                texture.id = TextureFromFile(str.C_Str(), this->directory);
                texture.type = typeName;
                texture.path = str.C_Str();
                textures.push_back(texture);
                textures_loaded.push_back(texture);
            }
        }
        return textures;
    }
};


unsigned int TextureFromFile(const char *path, const string &directory, bool gamma)
{
    string filename = string(path);
    filename = directory + '/' + filename;

    unsigned int textureID;
    glGenTextures(1, &textureID);

    int width, height, nrComponents;
    unsigned char *data = stbi_load(filename.c_str(), &width, &height, &nrComponents, 0);
    if (data)
    {
        GLenum format = GL_RGB;
        if (nrComponents == 1)
            format = GL_RED;
        else if (nrComponents == 3)
            format = GL_RGB;
        else if (nrComponents == 4)
            format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
    }
    else
    {
        std::cout << "Texture failed to load at path: " << filename << std::endl;
        stbi_image_free(data);
    }

    return textureID;
}
#endif
