#pragma once
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

namespace marlinspike {
template<class T>
std::string to_text(const T& value) {
    if constexpr (std::is_convertible_v<T, std::string_view>) {
        return std::string(std::string_view(value));
    } else if constexpr (std::is_same_v<T, bool>) {
        return value ? "true" : "false";
    } else {
        std::ostringstream stream;
        stream << value;
        return stream.str();
    }
}
} // namespace marlinspike
