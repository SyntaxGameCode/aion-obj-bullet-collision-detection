#include "data.h"

#include <fstream>
#include <filesystem>

#include "logging.h"

Data::Data(const std::string& fileName)
	: m_isLoaded(false)
{
	load(fileName);
}

int Data::load(const std::string& fileName)
{
	if (m_isLoaded)
	{
		return 3;
	}

	const std::vector<std::string> prefix = { "./", "../", "../../", "../../../", "../../../../" };
	std::string fullPath;

	int index = -1;

	{
		const size_t numPrefixes = prefix.size();

		const std::string iniFileName = fileName + ".ini";

		for (size_t i = 0; i < numPrefixes; ++i)
		{
			fullPath = prefix[i] + iniFileName;

			if (std::filesystem::is_regular_file(fullPath))
			{
				index = static_cast<int>(i);
				break;
			}
		}
	}

	if (index < 0)
	{
		log_message(LogLevel::error, "scene_config_not_found", {
			{"config", fileName + ".ini"}});
		return 1;
	}

	std::vector<std::string> objs;
	std::ifstream ini(fullPath);

	if (!ini.is_open())
	{
		return 2;
	}

	std::string sceneName;
	while (ini >> sceneName)
	{
		objs.push_back(sceneName);
	}

	ini.close();
	if (objs.empty())
	{
		log_message(LogLevel::error, "scene_config_empty", {{"path", fullPath}});
		return 4;
	}

	for (const auto& obj : objs)
	{
		auto scene = std::make_unique<Scene>();
		const int sceneResult = scene->load(obj);
		if (sceneResult != 0)
		{
			log_message(LogLevel::error, "scene_load_error", {
				{"scene", obj},
				{"code", std::to_string(sceneResult)}});
			return 4;
		}

		auto world = std::make_unique<World>();
		const int worldResult = world->spawn(*scene);
		if (worldResult != 0)
		{
			return 5;
		}
		m_scenes.push_back(std::move(scene));
		m_worlds.push_back(std::move(world));
		log_message(LogLevel::info, "scene_loaded", {{"scene", obj}});
	}

	m_isLoaded = true;
	return 0;
}

bool Data::is_loaded() const noexcept
{
	return m_isLoaded;
}

World* Data::get_world(const std::string& sceneName) const
{
	for (size_t index = 0; index < m_scenes.size(); ++index)
	{
		if (m_scenes[index]->get_name() == sceneName)
		{
			return m_worlds[index].get();
		}
	}

	return nullptr;
}
