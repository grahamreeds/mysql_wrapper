#pragma once

#include <cstdlib>
#include <iostream>
#include <string>

namespace utility
{

    /**
     * @brief A poor mans expected!
     */
    template<typename T>
    struct conversion_result
    {
        T value = {};
        bool ok = false;
        std::string error;
    };

    /**
     * @brief A safe conversion of returned data from MySQL to an integer
     * @param s A pointer to the returned data. Can be NULL.
     * @param base The base if it needs to be different.
     */
    conversion_result<long> to_long(const char* s, int base = 10)
    {
        if (!s) { return { .value = 0, .ok = false, .error = "null pointer" }; }
        errno = 0; char* end; const long v = std::strtol(s, &end, base);
        if (end == s) { return { .value = 0, .ok = false, .error = "no valid digits" }; }
        if (errno == ERANGE) { return { .value = v, .ok = false, .error = "overflow/underflow" }; }
        if (*end != '\0') { return { .value = v, .ok = false, .error = "trailing garbage: " + std::string(end) }; }
        return { .value = v, .ok = true, .error = {} };
    }

    /**
     * @brief A safe conversion of returned data from MySQL to a long
     * @param s A pointer to the returned data. Can be NULL.
     * @param base The base if it needs to be different.
     */
    conversion_result<int> to_integer(const char* s, int base = 10)
    {
        if (!s) { return { .value = 0, .ok = false, .error = "null pointer" }; }
        try {
            errno = 0; std::size_t end;{} const int v = std::stoi(s, &end, base);
            // if (end == s) { return { .value = 0, .ok = false, .error = "no valid digits" }; }
            if (errno == ERANGE) { return { .value = v, .ok = false, .error = "overflow/underflow" }; }
            //if (*end != '\0') { return { .value = v, .ok = false, .error = "trailing garbage: " + std::string(end) }; }
            return { .value = v, .ok = true, .error = {} };
        } catch (std::invalid_argument const& ex) {
            std::cerr << "std::invalid_argument::what(): " << ex.what() << std::endl; // NOLINT
        }
        return { .value = 0, .ok = false, .error = "error" };
    }

    /**
     * @brief A safe conversion of returned data from MySQL to a float
     * @param s A pointer to the returned data. Can be NULL.
     */
    conversion_result<float> to_float(const char* s)
    {
        if (!s) { return { .value = 0.0, .ok = false, .error = "null pointer" }; }
        errno = 0; char* end; const float v = std::strtof(s, &end);
        if (end == s) { return { .value = 0.0, .ok = false, .error = "no valid digits" }; }
        if (errno == ERANGE) { return { .value = v, .ok = false, .error = "overflow/underflow" }; }
        if (*end != '\0') { return { .value = v, .ok = false, .error = "trailing garbage: " + std::string(end) }; }
        return { .value = v, .ok = true, .error = {} };
    }

    /**
     * @brief A safe conversion of returned data from MySQL to a double
     * @param s A pointer to the returned data. Can be NULL.
     */
    conversion_result<double> to_double(const char* s)
    {
        if (!s) { return { .value = 0.0, .ok = false, .error = "null pointer"}; }
        errno = 0; char* end; const double v = std::strtod(s, &end);
        if (end == s) { return { .value = 0.0, .ok = false, .error = "no valid digits"}; }
        if (errno == ERANGE) { return { .value = v, .ok = false, .error = "overflow/underflow"}; }
        if (*end != '\0') { return { .value = v, .ok = false, .error = "trailing garbage: " + std::string(end)}; }
        return { .value = v, .ok = true, .error = {} };
    }

    /**
     * @brief A safe conversion of returned data from MySQL to a c sting
     * @param s A pointer to the returned data. Can be NULL.
     */
    conversion_result<const char*> to_cstr(const char* s, const char* fallback = "") noexcept
    {
        if (!s) { return { .value = fallback, .ok = false, .error = "null pointer" }; }
        return { .value = s, .ok = true, .error = {} };
    }
}
// namespace utility