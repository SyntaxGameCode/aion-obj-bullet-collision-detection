#pragma once

#include <string>

struct Collar
{
    Collar(std::string title);

    void set_title(const std::string& title);

    std::string const& get_title() const;

private:
    std::string m_title;
};
