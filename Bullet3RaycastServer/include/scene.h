#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ThirdPartyLibs/Wavefront/tiny_obj_loader.h"
#include "LinearMath/btVector3.h"
#include "BulletCollision/CollisionShapes/btTriangleMesh.h"
#include "BulletCollision/CollisionShapes/btBvhTriangleMeshShape.h"

#include "collar.h"

class Scene
{
    bt_tinyobj::attrib_t m_attrib;
    std::vector<bt_tinyobj::shape_t> m_shapes;
    std::vector<std::unique_ptr<btTriangleMesh>> m_meshes;
    std::vector<std::unique_ptr<Collar>> m_collars;
    std::vector<std::unique_ptr<btBvhTriangleMeshShape>> m_meshShapes;

    bool m_isLoaded;

    std::string m_name;

public:
    Scene();

    Scene(std::string fileName);

    ~Scene() = default;

    std::vector<btCollisionShape*> get_bvh_triangle_mesh_shapes() const;

    int load(std::string fileName);

    const std::string& get_name() const;
};
