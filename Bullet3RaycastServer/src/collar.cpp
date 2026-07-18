#include "collar.h"

Collar::Collar(std::string title)
{
    m_title = title;
}

void Collar::set_title(const std::string& title)
{
    m_title = title;
}

std::string const& Collar::get_title() const
{
    return m_title;
}
