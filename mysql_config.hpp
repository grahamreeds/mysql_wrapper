#pragma once

#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <string>

inline const char *option_file(std::span<const char *const> candidates,
                               const char *override_env_var = nullptr)
{
    if (override_env_var != nullptr)
    {
        if (const char *override_path = std::getenv(override_env_var);
            override_path && *override_path != '\0')
        {
            if (std::filesystem::exists(override_path))
            {
                return override_path;
            }

            throw std::runtime_error(
                std::string(override_env_var) + " points to a missing file: " + override_path);
        }
    }

    for (const char *path : candidates)
    {
        if (std::filesystem::exists(path))
        {
            return path;
        }
    }

    std::string message = "Unable to locate option file. Checked";
    for (const char *path : candidates)
    {
        message += " ";
        message += path;
    }

    throw std::runtime_error(message);
}

inline const char *option_file(std::initializer_list<const char *> candidates,
                               const char *override_env_var = nullptr)
{
    return option_file(std::span(candidates.begin(), candidates.size()), override_env_var);
}
