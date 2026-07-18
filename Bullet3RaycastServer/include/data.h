#pragma once

#include "scene.h"
#include "world.h"

#include <memory>
#include <vector>
#include <string>

class Data
{
    std::vector<std::unique_ptr<Scene>> m_scenes;
    std::vector<std::unique_ptr<World>> m_worlds;

    bool m_isLoaded;

public:
    explicit Data(const std::string& fileName);

    ~Data() = default;

    Data(const Data&) = delete;
    Data& operator=(const Data&) = delete;

    int load(const std::string& fileName);

    bool is_loaded() const noexcept;

    World* get_world(const std::string& sceneName) const;
};
