#pragma once

#include <stdexcept>

namespace cyfrin::test
{
inline void expect(bool expression, const char* message)
{
    if (!expression)
        throw std::runtime_error(message);
}
} // namespace cyfrin::test
