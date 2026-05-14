#pragma once

#include <cstdlib>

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
     * @brief A safe conversion of returned data from MySQL to a long
     * @param s A pointer to the returned data. Can be NULL.
	 * @param base The base if it needs to be different.
     */
    conversion_result<long> to_integer(const char* s, int base = 10)
    {
        if (!s) { return {0, false, "null pointer"}; }
        errno = 0; char* end; const long v = strtol(s, &end, base);
        if (end == s) { return {0, false, "no valid digits"}; }
        if (errno == ERANGE) { return {v, false, "overflow/underflow"}; }
        if (*end != '\0') { return {v, false, "trailing garbage: " + std::string(end)}; }
        return {v, true, {}};
    }

	/**
     * @brief A safe conversion of returned data from MySQL to a double
     * @param s A pointer to the returned data. Can be NULL.
     */
    conversion_result<double> to_double(const char* s)
    {
        if (!s) { return {0.0, false, "null pointer"}; }
        errno = 0; char* end; const double v = strtod(s, &end);
        if (end == s) { return {0.0, false, "no valid digits"}; }
        if (errno == ERANGE) { return {v, false, "overflow/underflow"}; }
        if (*end != '\0') { return {v, false, "trailing garbage: " + std::string(end)}; }
        return {v, true, {}};
    }

	/**
     * @brief A safe conversion of returned data from MySQL to a c sting
     * @param s A pointer to the returned data. Can be NULL.
     */
    conversion_result<const char*> to_cstr(const char* s, const char* fallback = "") noexcept
    {
        if (!s) { return { fallback, false, "null pointer"}; } 
        return {s, true, {}};
    }
}
// namespace utility