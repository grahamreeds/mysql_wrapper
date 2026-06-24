#pragma once

#include <mariadb/mysql.h>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include "mysql_exception.hpp"

/**
 * @brief Wrapper around a buffered MySQL result set.
 *
 * This class stores the result of `mysql_store_result()` and provides simple
 * row-based access by column index or column name.
 */
class mysql_result
{
public:
    /** @brief Lightweight view over a single row in a result set. */
    class row
    {
    public:
        /**
         * @brief Construct a row view.
         * @param r Raw MySQL row pointer.
         * @param m Map from column names to indices.
         */
        row(MYSQL_ROW r, const std::unordered_map<std::string, unsigned>* m)
            : row_(r), map_(m) {}

        /** @brief Return true when the row contains data. */
        explicit operator bool() const
        {
            return row_ != nullptr;
        }

        /**
         * @brief Access a column by numeric index.
         * @param i Zero-based column index.
         * @return Pointer to the column value or `nullptr` for SQL NULL.
         */
        const char* operator[](unsigned i) const
        {
            if (!row_)
            {
                throw std::logic_error("Attempted to access a column on an empty row");
            }
            return row_ ? row_[i] : nullptr;
        }

        /**
         * @brief Access a column by name.
         * @param name Column name as returned by MySQL.
         * @return Pointer to the column value or `nullptr` for SQL NULL.
         */
        const char* operator()(const std::string& name) const
        {
            if (!row_)
            {
                throw std::logic_error("Attempted to access a named column on an empty row");
            }
            if (!map_)
            {
                throw std::logic_error("Column map is not available");
            }
            auto it = map_->find(name);
            if (it == map_->end())
            {
                throw std::out_of_range("Column not found: " + name);
            }
            return row_[it->second];
        }

        /**
         * @brief Returns the accessed column by type.
         * @param name Column name as returned by MySQL.
         * @return Value of the column or throws if NULL.
         */
        template<typename T>
        T get(const std::string& name) const
        {
            const char* val = (*this)(name);
            if (val == nullptr) { throw std::runtime_error("NULL value for column: " + name); }
            if constexpr (std::is_same_v<T, std::string>) { return std::string(val); }
            try
            {
// NOLINTBEGIN(bugprone-branch-clone)
                if constexpr (std::is_same_v<T, int>) { return std::stoi(val); }
                else if constexpr (std::is_same_v<T, unsigned int>) { return std::stoul(val); }
                else if constexpr (std::is_same_v<T, long>) { return std::stol(val); }
                else if constexpr (std::is_same_v<T, long long>) { return std::stoll(val); }
                else if constexpr (std::is_same_v<T, unsigned long>) { return std::stoul(val); }
                else if constexpr (std::is_same_v<T, unsigned long long>) { return std::stoull(val); }
                else if constexpr (std::is_same_v<T, float>) { return std::stof(val); }
                else if constexpr (std::is_same_v<T, double>) { return std::stod(val); }
                else if constexpr (std::is_same_v<T, long double>) { return std::stold(val); }
                else if constexpr (std::is_same_v<T, bool>) { return std::stoi(val) != 0; }
                else { static_assert(!sizeof(T), "Unsupported type for get<T>()"); }
// NOLINTEND(bugprone-branch-clone)
            }
            catch(const std::exception& ex)
            {
                throw std::runtime_error(
                            "Failed to convert column '" + name + "' value '" + val + "' to int: " + ex.what()
                );
            }
            
        }

        /**
         * @brief Returns the accessed column by type. Delegates to @get if non-NULL.
         * @param name Column name as returned by MySQL.
         * @return Value of the column or nullopt if NULL.
         */
        template<typename T>
        std::optional<T> get_optional(const std::string& name) const
        {
            const char* val = (*this)(name);
            if (val == nullptr) { return std::nullopt; }
            return { get<T>(name), true };
        }

    private:
        MYSQL_ROW row_;
        const std::unordered_map<std::string, unsigned>* map_{};
    };

    /**
     * @brief Buffer the current result set from a connection.
     * @param conn Connection handle that has just executed a statement.
     */
    explicit mysql_result(MYSQL* conn)
        : res_(mysql_store_result(conn))
    {
        if (!res_)
        {
            if (mysql_field_count(conn) != 0)
            {
                throw mysql_exception::from_connection("mysql_store_result() failed", conn);
            }
            return;
        }

        unsigned int count = mysql_num_fields(res_);
        MYSQL_FIELD* fields = mysql_fetch_fields(res_);
        for (unsigned int i = 0; i < count; ++i)
        {
            field_map_[fields[i].name] = i;
        }
    }

    /** @brief Release the underlying MySQL result set. */
    ~mysql_result()
    {
        if (res_)
        {
            mysql_free_result(res_);
        }
    }

    mysql_result(const mysql_result&) = delete;
    mysql_result& operator=(const mysql_result&) = delete;

    /** @brief Move a result set without copying underlying result data. */
    mysql_result(mysql_result&& other) noexcept 
        : res_(other.res_), field_map_(std::move(other.field_map_))
    {
        other.res_ = nullptr;
    }

    /**
     * @brief Fetch the next row from the result set.
     * @return A row view that converts to `false` when no more rows exist.
     */
    row fetch()
    {
        if (!res_)
        {
            return { nullptr, &field_map_ };
        }
        return { mysql_fetch_row(res_), &field_map_ };
    }

    /** @brief Return the number of columns in the result set. */
    unsigned int num_fields() const
    {
        return res_ ? mysql_num_fields(res_) : 0;
    }

private:
    MYSQL_RES* res_{nullptr};
    std::unordered_map<std::string, unsigned int> field_map_;
};
