#pragma once

#include <mariadb/mysql.h>
#include <vector>
#include <string>
#include <stdexcept>
#include <cstring>
#include <utility>
#include "mysql_exception.hpp"

/**
 * @brief Wrapper around a prepared MySQL statement.
 *
 * Supports binding integer and string parameters by index and executing the
 * statement repeatedly with new bound values.
 */
class mysql_statement
{
public:
    /**
     * @brief Prepare a SQL statement against a connection.
     * @param conn Connection handle used to create the statement.
     * @param sql SQL text containing `?` parameter placeholders.
     */
    explicit mysql_statement(MYSQL* conn, const std::string& sql)
        : conn_(conn), stmt_(mysql_stmt_init(conn)), sql_(sql)
    {
        if (!stmt_)
        {
            throw mysql_exception::from_connection("mysql_stmt_init() failed", conn_, sql_);
        }

        if (mysql_stmt_prepare(stmt_, sql.c_str(), sql.size()) != 0)
        {
            throw_error("mysql_stmt_prepare() failed");
        }

        param_count_ = mysql_stmt_param_count(stmt_);
        bindings_.resize(param_count_);
        params_.resize(param_count_);
    }

    /** @brief Close the prepared statement handle. */
    ~mysql_statement()
    {
        if (stmt_)
        {
            mysql_stmt_close(stmt_);
        }
    }

    // non-copyable
    mysql_statement(const mysql_statement&) = delete;
    mysql_statement& operator=(const mysql_statement&) = delete;

    /** @brief Move a prepared statement without duplicating the handle. */
    mysql_statement(mysql_statement&& other) noexcept
        : conn_(other.conn_), stmt_(other.stmt_),
          sql_(std::move(other.sql_)),
          bindings_(std::move(other.bindings_)),
          params_(std::move(other.params_)),
          param_count_(other.param_count_)
    {
        other.stmt_ = nullptr;
    }

    /** @brief Move-assign a prepared statement handle. */
    mysql_statement& operator=(mysql_statement&& other) noexcept
    {
        if (this != &other)
        {
            cleanup();
            conn_ = other.conn_;
            stmt_ = other.stmt_;
            bindings_ = std::move(other.bindings_);
            params_ = std::move(other.params_);
            param_count_ = other.param_count_;
            sql_ = std::move(other.sql_);
            other.stmt_ = nullptr;
        }
        return *this;
    }

    // ---- Binding API ----

    /**
     * @brief Bind an integer parameter by index.
     * @param index Zero-based parameter index.
     * @param value Integer value to bind.
     * @return Reference to this statement for fluent chaining.
     */
    mysql_statement& bind_int(unsigned index, int value) &
    {
        ensure_index(index);

        auto& param = params_[index];
        param.buffer.resize(sizeof(int));
        std::memcpy(param.buffer.data(), &value, sizeof(int));
        param.length = 0;

        auto& b = bindings_[index];
        std::memset(&b, 0, sizeof(b));
        b.buffer_type = MYSQL_TYPE_LONG;
        b.buffer = param.buffer.data();

        return *this;
    }

    /**
     * @brief Bind an integer parameter on a temporary statement.
     * @param index Zero-based parameter index.
     * @param value Integer value to bind.
     * @return Rvalue reference for fluent chaining on temporaries.
     */
    mysql_statement&& bind_int(unsigned index, int value) &&
    {
        bind_int(index, value);
        return std::move(*this);
    }

    /**
     * @brief Bind a string parameter by index.
     * @param index Zero-based parameter index.
     * @param value String value to bind.
     * @return Reference to this statement for fluent chaining.
     */
    mysql_statement& bind_string(unsigned index, const std::string& value) &
    {
        ensure_index(index);

        auto& param = params_[index];
        param.buffer.assign(value.begin(), value.end());
        param.length = value.size();

        auto& b = bindings_[index];
        std::memset(&b, 0, sizeof(b));
        b.buffer_type = MYSQL_TYPE_STRING;
        b.buffer = param.buffer.data();
        b.buffer_length = value.size();
        b.length = &param.length;

        return *this;
    }

    /**
     * @brief Bind a string parameter on a temporary statement.
     * @param index Zero-based parameter index.
     * @param value String value to bind.
     * @return Rvalue reference for fluent chaining on temporaries.
     */
    mysql_statement&& bind_string(unsigned index, const std::string& value) &&
    {
        bind_string(index, value);
        return std::move(*this);
    }

    /**
     * @brief Execute the prepared statement with its current bound values.
     */
    void execute()
    {
        if (!bindings_.empty())
        {
            if (mysql_stmt_bind_param(stmt_, bindings_.data()) != 0)
            {
                throw_error("mysql_stmt_bind_param() failed");
            }
        }

        if (mysql_stmt_execute(stmt_) != 0)
        {
            throw_error("mysql_stmt_execute() failed");
        }
    }

private:
    struct bound_param
    {
        std::vector<char> buffer;
        unsigned long length{0};
    };

    MYSQL* conn_{};
    MYSQL_STMT* stmt_{};
    std::string sql_;
    std::vector<MYSQL_BIND> bindings_;
    std::vector<bound_param> params_;
    unsigned long param_count_{};

    void ensure_index(unsigned index)
    {
        if (index >= param_count_)
        {
            throw std::out_of_range("Parameter index out of range");
        }
    }

    void cleanup()
    {
        if (stmt_)
        {
            mysql_stmt_close(stmt_);
            stmt_ = nullptr;
        }
    }

    [[noreturn]] void throw_error(const std::string& prefix) const
    {
        throw mysql_exception::from_statement(prefix, stmt_, sql_);
    }
};
