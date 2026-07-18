#include "messages.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <vector>

namespace
{
void parse_without_throwing(const uint8_t* data, size_t size)
{
    try
    {
        const Request request(data, size);
        (void)request.isPointsIdentity();
    }
    catch (const std::exception&)
    {
    }
}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size == 0 || size > 4096)
    {
        return 0;
    }

    // Exercise malformed framing directly.
    parse_without_throwing(data, size);

    // Also construct a structurally valid frame so mutations reach names and
    // floating-point decoding instead of being rejected at the first marker.
    const size_t nameSize = std::min(
        std::max<size_t>(1, size % (protocol::max_name_size + 1)),
        protocol::max_name_size);
    std::vector<uint8_t> frame(protocol::request_fixed_size + nameSize, 0);
    frame[0] = protocol::start_marker;
    frame[1] = static_cast<uint8_t>(frame.size() >> 8U);
    frame[2] = static_cast<uint8_t>(frame.size() & 0xFFU);
    frame[3] = static_cast<uint8_t>(nameSize >> 8U);
    frame[4] = static_cast<uint8_t>(nameSize & 0xFFU);

    for (size_t index = 0; index < nameSize + sizeof(double) * 6; ++index)
    {
        frame[5 + index] = data[index % size];
    }
    frame.back() = protocol::end_marker;
    parse_without_throwing(frame.data(), frame.size());
    return 0;
}
