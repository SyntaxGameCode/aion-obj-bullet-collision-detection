#include "scene.h"

#include <algorithm>
#include <filesystem>

#include "Utils/b3BulletDefaultFileIO.h"

#include "collar.h"
#include "logging.h"

namespace
{
// Bullet stores a triangle index and a mesh-part index in a signed 32-bit
// value. Keep chunks comfortably below Bullet's per-part limit (about 2.1M).
constexpr size_t max_triangles_per_mesh = 1'000'000;
}

Scene::Scene()
	: m_isLoaded(false)
{
}

Scene::Scene(std::string fileName)
	: Scene()
{
    load(fileName);
}

int Scene::load(std::string fileName)
{
	if (m_isLoaded)
	{
		return 3;
	}

	const std::vector<std::string> prefix = {
		"./data/", "../data/", "../../data/", "../../../data/", "../../../../data/"};
	std::string fullPath;

	int index = -1;

	{
		const size_t numPrefixes = prefix.size();

		for (size_t i = 0; i < numPrefixes; ++i)
		{
			fullPath = prefix[i] + fileName;

			if (std::filesystem::is_regular_file(fullPath))
			{
				index = static_cast<int>(i);
				break;
			}
		}
	}

	if (index < 0)
	{
		log_message(LogLevel::error, "obj_not_found", {{"scene", fileName}});
		return 1;
	}

	log_message(LogLevel::debug, "obj_load_started", {{"path", fullPath}});

	b3BulletDefaultFileIO fileIO;
	std::string err = bt_tinyobj::LoadObj(m_attrib, m_shapes, fullPath.c_str(), prefix[index].c_str(), &fileIO);

	if (!err.empty())
	{
		log_message(LogLevel::error, "obj_parse_failed", {
			{"scene", fileName},
			{"error", err}});
		return 2;
	}

	log_message(LogLevel::debug, "obj_parsed", {
		{"scene", fileName},
		{"shapes", std::to_string(m_shapes.size())}});

	for (bt_tinyobj::shape_t& shape : m_shapes)
	{
		if (shape.mesh.indices.empty() || shape.mesh.indices.size() % 3 != 0)
		{
			log_message(LogLevel::error, "obj_invalid_triangle_indices", {
				{"scene", fileName},
				{"shape", shape.name}});
			return 2;
		}

		for (size_t chunkStart = 0; chunkStart < shape.mesh.indices.size();
			 chunkStart += max_triangles_per_mesh * 3)
		{
			const size_t chunkEnd = std::min(
				shape.mesh.indices.size(),
				chunkStart + max_triangles_per_mesh * 3);
			auto mesh = std::make_unique<btTriangleMesh>();
			btTriangleMesh* meshPointer = mesh.get();
			m_meshes.push_back(std::move(mesh));

			for (size_t j = chunkStart; j < chunkEnd; j += 3)
			{
				int index0 = shape.mesh.indices[j + 0].vertex_index;
				int index1 = shape.mesh.indices[j + 1].vertex_index;
				int index2 = shape.mesh.indices[j + 2].vertex_index;
				const size_t vertexCount = m_attrib.vertices.size() / 3;
				if (index0 < 0 || index1 < 0 || index2 < 0 ||
					static_cast<size_t>(index0) >= vertexCount ||
					static_cast<size_t>(index1) >= vertexCount ||
					static_cast<size_t>(index2) >= vertexCount)
				{
					log_message(LogLevel::error, "obj_invalid_vertex_reference", {
						{"scene", fileName},
						{"shape", shape.name}});
					return 2;
				}

				btVector3 vertex0 = {
					m_attrib.vertices[index0 * 3 + 0],
					m_attrib.vertices[index0 * 3 + 1],
					m_attrib.vertices[index0 * 3 + 2]
				};
				btVector3 vertex1 = {
					m_attrib.vertices[index1 * 3 + 0],
					m_attrib.vertices[index1 * 3 + 1],
					m_attrib.vertices[index1 * 3 + 2]
				};
				btVector3 vertex2 = {
					m_attrib.vertices[index2 * 3 + 0],
					m_attrib.vertices[index2 * 3 + 1],
					m_attrib.vertices[index2 * 3 + 2]
				};

				meshPointer->addTriangle(vertex0, vertex1, vertex2, false);
			}

			auto collar = std::make_unique<Collar>(shape.name);
			Collar* collarPointer = collar.get();
			m_collars.push_back(std::move(collar));

			auto meshShape = std::make_unique<btBvhTriangleMeshShape>(meshPointer, true, true);
			meshShape->setUserPointer(collarPointer);
			m_meshShapes.push_back(std::move(meshShape));
		}
	}

	m_isLoaded = true;

	m_name = fileName;

    return 0;
}

std::vector<btCollisionShape*> Scene::get_bvh_triangle_mesh_shapes() const
{
	std::vector<btCollisionShape*> result;

	for (const auto& meshShape : m_meshShapes)
	{
		result.push_back(meshShape.get());
	}

	return result;
}

const std::string& Scene::get_name() const
{
	return m_name;
}
