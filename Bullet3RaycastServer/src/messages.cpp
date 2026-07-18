#include "messages.h"

#include "collar.h"
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace
{
uint64_t byteswap_u64(uint64_t value)
{
    return ((value & 0x00000000000000FFULL) << 56U) |
           ((value & 0x000000000000FF00ULL) << 40U) |
           ((value & 0x0000000000FF0000ULL) << 24U) |
           ((value & 0x00000000FF000000ULL) << 8U) |
           ((value & 0x000000FF00000000ULL) >> 8U) |
           ((value & 0x0000FF0000000000ULL) >> 24U) |
           ((value & 0x00FF000000000000ULL) >> 40U) |
           ((value & 0xFF00000000000000ULL) >> 56U);
}

uint64_t host_to_big_endian(uint64_t value)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return value;
#else
    return byteswap_u64(value);
#endif
}

uint16_t read_u16_be(const uint8_t* source)
{
    return static_cast<uint16_t>(
        (static_cast<uint16_t>(source[0]) << 8U) |
        static_cast<uint16_t>(source[1]));
}

double read_double_be(const uint8_t* source)
{
    uint64_t bits;
    std::memcpy(&bits, source, sizeof(bits));
    bits = host_to_big_endian(bits);
    double value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

void write_u16_be(uint8_t* destination, uint16_t value)
{
    destination[0] = static_cast<uint8_t>(value >> 8U);
    destination[1] = static_cast<uint8_t>(value & 0xFFU);
}

void write_double_be(uint8_t* destination, double value)
{
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    bits = host_to_big_endian(bits);
    std::memcpy(destination, &bits, sizeof(bits));
}

uint8_t* write_error_response(uint8_t* buffer, uint8_t error)
{
    buffer[0] = protocol::start_marker;
    write_u16_be(buffer + 1, 5);
    buffer[3] = error;
    buffer[4] = protocol::end_marker;
    return buffer;
}
}

Request::Request(const uint8_t* buffer, size_t size)
{
    if (buffer == nullptr || size < protocol::request_fixed_size)
    {
        throw std::invalid_argument("request buffer is too small");
    }

    unsigned int offset = 0;

    m_start = *(uint8_t*)(buffer + offset);
    offset += 1;
    m_size = read_u16_be(buffer + offset);
    offset += 2;

    m_len = read_u16_be(buffer + offset);
    offset += 2;
    if (m_size != size || m_len == 0 || m_len > protocol::max_name_size ||
        size != protocol::request_fixed_size + m_len)
    {
        throw std::invalid_argument("request contains invalid lengths");
    }
    m_name = std::string((char*)buffer + offset, m_len);
    offset += m_len;

    m_x0 = read_double_be(buffer + offset);
    offset += 8;
    m_y0 = read_double_be(buffer + offset);
    offset += 8;
    m_z0 = read_double_be(buffer + offset);
    offset += 8;

    m_x1 = read_double_be(buffer + offset);
    offset += 8;
    m_y1 = read_double_be(buffer + offset);
    offset += 8;
    m_z1 = read_double_be(buffer + offset);
    offset += 8;

    m_end = *(uint8_t*)(buffer + offset);
    offset += 1;

    if (m_start != protocol::start_marker || m_end != protocol::end_marker ||
        !std::isfinite(m_x0) || !std::isfinite(m_y0) || !std::isfinite(m_z0) ||
        !std::isfinite(m_x1) || !std::isfinite(m_y1) || !std::isfinite(m_z1))
    {
        throw std::invalid_argument("request contains invalid values");
    }
}

Response::Response(btCollisionWorld::AllHitsRayResultCallback allResults, btVector3 from, btVector3 to)
    : m_start(0xF0), m_size(6), m_end(0xFF)
{
    for (int i = 0; i < allResults.m_hitFractions.size(); i++)
    {
        const Collar* collar = (Collar*)allResults.m_collisionObjects[i]->getUserPointer();
        btScalar hitFraction = allResults.m_hitFractions[i];
        btVector3 p = from.lerp(to, hitFraction);

        const std::string& name = collar->get_title();

        const size_t hitSize = 2 + name.length() + sizeof(double) * 3;
        if (name.length() > std::numeric_limits<uint16_t>::max() ||
            static_cast<size_t>(m_size) + hitSize > protocol::max_message_size)
        {
            break;
        }

        m_hits.push_back(Hit_t{
            (uint16_t)name.length(),
            name.c_str(),
            p.x(), p.y(), p.z()
            });

        m_size += static_cast<uint16_t>(hitSize);

    }

    m_count = m_hits.size();
}

uint8_t* Response::to_buffer(uint8_t* buffer, size_t size)
{
    if (buffer == nullptr || size < m_size)
    {
        throw std::invalid_argument("response buffer is too small");
    }

    unsigned int offset = 0;

    *(uint8_t*)(buffer + offset) = m_start;
    offset += 1;
    write_u16_be(buffer + offset, m_size);
    offset += 2;

    write_u16_be(buffer + offset, m_count);
    offset += 2;

    for (Hit_t& hit : m_hits)
    {
        write_u16_be(buffer + offset, hit.m_len);
        offset += 2;

        std::memcpy(buffer + offset, hit.m_name.data(), hit.m_len);
        offset += hit.m_len;
    }

    for (Hit_t& hit : m_hits)
    {
        write_double_be(buffer + offset, hit.m_x);
        offset += 8;
        write_double_be(buffer + offset, hit.m_y);
        offset += 8;
        write_double_be(buffer + offset, hit.m_z);
        offset += 8;
    }

    *(uint8_t*)(buffer + offset) = m_end;
    offset += 1;

    return buffer;
}

bool Request::isPointsIdentity() const noexcept
{
    return m_x0 == m_x1 && m_y0 == m_y1 && m_z0 == m_z1;
}

ResponseIdentityError::ResponseIdentityError()
    : m_start(protocol::start_marker), m_size(5), m_identityError(0xFC), m_end(protocol::end_marker)
{}

uint8_t* ResponseIdentityError::to_buffer(uint8_t* buffer)
{
    return write_error_response(buffer, m_identityError);
}

ResponseFormatError::ResponseFormatError()
    : m_start(protocol::start_marker), m_size(5), m_formatError(0xFE), m_end(protocol::end_marker)
{}

uint8_t* ResponseFormatError::to_buffer(uint8_t* buffer)
{
    return write_error_response(buffer, m_formatError);
}

ResponseSceneError::ResponseSceneError()
    : m_start(protocol::start_marker), m_size(5), m_sceneError(0xFD), m_end(protocol::end_marker)
{}

uint8_t* ResponseSceneError::to_buffer(uint8_t* buffer)
{
    return write_error_response(buffer, m_sceneError);
}
