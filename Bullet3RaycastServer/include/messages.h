#pragma once

#include <string>
#include <vector>
#include <stdint.h>

#include "btBulletDynamicsCommon.h"

namespace protocol
{
constexpr uint8_t start_marker = 0xF0;
constexpr uint8_t end_marker = 0xFF;
constexpr size_t header_size = 3;
constexpr size_t request_fixed_size = 54;
constexpr size_t max_name_size = 1024;
constexpr size_t max_request_size = request_fixed_size + max_name_size;
constexpr size_t max_message_size = UINT16_MAX;
}

typedef struct Request
{
    uint8_t m_start;
    uint16_t m_size;

    uint16_t m_len;
    std::string m_name;

    double m_x0, m_y0, m_z0;
    double m_x1, m_y1, m_z1;

    uint8_t m_end;

    Request(const uint8_t* buffer, size_t size);

    bool isPointsIdentity() const noexcept;
} Request_t;

typedef struct Response
{
    typedef struct Hit {
        uint16_t m_len;
        std::string m_name;
        double m_x, m_y, m_z;
    } Hit_t;

    uint8_t m_start;
    uint16_t m_size;
    uint16_t m_count;
    std::vector<Hit_t> m_hits;
    uint8_t m_end;

    Response(btCollisionWorld::AllHitsRayResultCallback allResults, btVector3 from, btVector3 to);

    uint8_t* to_buffer(uint8_t* buffer, size_t size);
} Response_t;

typedef struct ResponseIdentityError
{
    uint8_t m_start;
    uint16_t m_size;
    uint8_t m_identityError;
    uint8_t m_end;

    ResponseIdentityError();

    uint8_t* to_buffer(uint8_t* buffer);
} ResponseIdentityError_t;

typedef struct ResponseFormatError
{
    uint8_t m_start;
    uint16_t m_size;
    uint8_t m_formatError;
    uint8_t m_end;

    ResponseFormatError();

    uint8_t* to_buffer(uint8_t* buffer);
} ResponseFormatError_t;

typedef struct ResponseSceneError
{
    uint8_t m_start;
    uint16_t m_size;
    uint8_t m_sceneError;
    uint8_t m_end;

    ResponseSceneError();

    uint8_t* to_buffer(uint8_t* buffer);
} ResponseSceneError_t;
