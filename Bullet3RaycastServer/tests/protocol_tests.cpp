#include "messages.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
void write_u16_be(uint8_t* destination, uint16_t value)
{
    destination[0] = static_cast<uint8_t>(value >> 8U);
    destination[1] = static_cast<uint8_t>(value & 0xFFU);
}

void write_double_be(uint8_t* destination, double value)
{
    uint8_t bytes[sizeof(value)];
    std::memcpy(bytes, &value, sizeof(value));
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    std::reverse(std::begin(bytes), std::end(bytes));
#endif
    std::memcpy(destination, bytes, sizeof(value));
}

std::vector<uint8_t> make_request(const std::string& scene)
{
    std::vector<uint8_t> buffer(protocol::request_fixed_size + scene.size());
    buffer[0] = protocol::start_marker;
    write_u16_be(buffer.data() + 1, static_cast<uint16_t>(buffer.size()));
    write_u16_be(buffer.data() + 3, static_cast<uint16_t>(scene.size()));
    std::memcpy(buffer.data() + 5, scene.data(), scene.size());

    size_t offset = 5 + scene.size();
    for (double coordinate : {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})
    {
        write_double_be(buffer.data() + offset, coordinate);
        offset += sizeof(double);
    }
    buffer[offset] = protocol::end_marker;
    return buffer;
}

template <typename Function>
void expect_invalid_argument(Function function)
{
    bool thrown = false;
    try
    {
        function();
    }
    catch (const std::invalid_argument&)
    {
        thrown = true;
    }
    assert(thrown);
}
}

int main()
{
    auto bytes = make_request("scene.obj");
    const Request request(bytes.data(), bytes.size());
    assert(request.m_name == "scene.obj");
    assert(request.m_x0 == 1.0);
    assert(request.m_z1 == 6.0);
    assert(!request.isPointsIdentity());

    auto wrongSize = bytes;
    write_u16_be(wrongSize.data() + 1, static_cast<uint16_t>(wrongSize.size() - 1));
    expect_invalid_argument([&] { Request invalid(wrongSize.data(), wrongSize.size()); });

    auto nonFinite = bytes;
    write_double_be(nonFinite.data() + 5 + request.m_name.size(), std::numeric_limits<double>::infinity());
    expect_invalid_argument([&] { Request invalid(nonFinite.data(), nonFinite.size()); });

    uint8_t error[5]{};
    ResponseFormatError formatError;
    formatError.to_buffer(error);
    assert(error[0] == 0xF0);
    assert(error[1] == 0x00 && error[2] == 0x05);
    assert(error[3] == 0xFE);
    assert(error[4] == 0xFF);

    return 0;
}
