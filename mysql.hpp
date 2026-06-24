#pragma once

#include <format>
#include "mysql_batch.hpp"
#include "mysql_exception.hpp"
#include "mysql_statement.hpp"
#include "mysql_result.hpp"
#include "mysql_transaction.hpp"
#include <mariadb/mysql.h>

/**
 * @brief Thin C++ wrapper around the MariaDB/MySQL C client API.
 *
 * Provides formatted queries, buffered results, prepared statements,
 * transaction handling, and multi-row batch execution.
 */
class mysql
{
public:
    /** @brief Create a closed-but-initialized MySQL client handle. */
    mysql() : conn_(mysql_init(nullptr))
    {
        if (!conn_)
        {
            throw std::runtime_error("mysql_init() failed");
        }
    }

    /** @brief Close the underlying connection handle. */
    ~mysql()
    {
        if (conn_)
        {
            mysql_close(conn_);
        }
    }

    // Non-copyable
    mysql(const mysql &) = delete;
    mysql &operator=(const mysql &) = delete;

    /** @brief Move a connection wrapper without duplicating the handle. */
    mysql(mysql &&other) noexcept : conn_(other.conn_)
    {
        other.conn_ = nullptr;
    }

    /** @brief Move-assign a connection wrapper. */
    mysql &operator=(mysql &&other) noexcept
    {
        if (this != &other)
        {
            cleanup();
            conn_ = other.conn_;
            other.conn_ = nullptr;
        }
        return *this;
    }

    /** @brief Close the underlying MySQL handle explicitly. */
    void close()
    {
        cleanup();
    }

    /**
     * @brief Set a MySQL client option before connecting.
     * @param option Option identifier from the MySQL C API.
     * @param arg Pointer to the option value.
     */
    void set_option(mysql_option option, const void *arg)
    {
        ensure_open();
        if (mysql_options(conn_, option, arg) != 0)
        {
            throw_error("mysql_options() failed");
        }
    }

    /**
     * @brief Open a database connection.
     * @param host Server hostname or empty for the library default.
     * @param user Username or empty for the library default.
     * @param password Password or empty for the library default.
     * @param database Default schema to select after connecting.
     * @param port TCP port or zero for the library default.
     */
    void connect(const std::string &host,
                 const std::string &user,
                 const std::string &password,
                 const std::string &database,
                 unsigned int port = 0)
    {
        ensure_open();
        if (!mysql_real_connect(conn_,
                                host.empty() ? nullptr : host.c_str(),
                                user.empty() ? nullptr : user.c_str(),
                                password.empty() ? nullptr : password.c_str(),
                                database.c_str(),
                                port,
                                nullptr,
                                0))
        {
            throw_error("mysql_real_connect() failed");
        }
    }

    /**
     * @brief Discards the current result set and all pending result sets on the connection.
     *
     * Intended for clearing a connection after a multi-statement query (or stored procedure
     * call) so it can be reused, without the caller needing to fetch any of the data.
     *
     * For each result set, this either frees it (if it produced rows, e.g. from a @c SELECT)
     * or confirms it correctly produced no result set (e.g. from an @c INSERT, @c UPDATE, or
     * @c DELETE) before advancing to the next one via @c mysql_next_result(). Iteration stops
     * once there are no more result sets.
     *
     * @throws mysql_exception If @c mysql_store_result() fails on any result set, or if
     *         @c mysql_next_result() reports an error while advancing to the next result set.
     *
     * @note If an exception is thrown, draining stops immediately and any result sets not
     *       yet processed remain pending on the connection. The connection should not be
     *       reused without further error handling in that case.
     */
    void discard()
    {
        MYSQL_RES *res = mysql_store_result(conn_);
        if (!res)
        {
            if (mysql_field_count(conn_) != 0)
            {
                throw mysql_exception::from_connection("mysql_store_result() failed", conn_);
            }
        }
        else
        {
            mysql_free_result(res);
        }

        int rc = 0;
        while ((rc = mysql_next_result(conn_)) == 0)
        {
            MYSQL_RES *res = mysql_store_result(conn_);
            if (!res)
            {
                if (mysql_field_count(conn_) != 0)
                {
                    throw mysql_exception::from_connection("mysql_store_result() failed", conn_);
                }
                continue;
            }

            mysql_free_result(res);
        }

        if (rc > 0)
        {
            throw mysql_exception::from_connection("mysql_next_result() failed", conn_);
        }
    }

    /**
     * @brief Execute SQL that does not need a result wrapper.
     * @param sql Raw SQL text.
     */
    void query(const std::string &sql)
    {
        query_raw(std::forward<const std::string &>(sql));
    }

    /**
     * @brief Execute formatted SQL that does not need a result wrapper.
     * @param fmt `std::format` SQL template.
     * @param args Values used to populate the SQL template.
     */
    template <typename... Args>
    void query(std::format_string<Args...> fmt, Args &&...args)
    {
        std::string sql = std::format(fmt, std::forward<Args>(args)...);
        query_raw(sql);
    }

    /**
     * @brief Execute formatted SQL and return a buffered result set.
     * @param fmt `std::format` SQL template.
     * @param args Values used to populate the SQL template.
     */
    template <typename... Args>
    mysql_result query_result(std::format_string<Args...> fmt, Args &&...args)
    {
        std::string sql = std::format(fmt, std::forward<Args>(args)...);
        return query_result(sql);
    }

    /**
     * @brief Execute SQL and return a buffered result set.
     * @param sql Raw SQL text.
     */
    mysql_result query_result(const std::string &sql)
    {
        ensure_open();
        if (mysql_query(conn_, sql.c_str()) != 0)
        {
            throw_error("mysql_query() failed", sql);
        }
        return mysql_result(conn_);
    }

    /**
     * @brief Escape a string for safe inclusion in literal SQL text.
     * @param input Unescaped input string.
     * @return Escaped string without surrounding quotes.
     */
    std::string escape(const std::string &input)
    {
        ensure_open();
        std::string out;
        out.resize(input.size() * 2 + 1);

        unsigned long len = mysql_real_escape_string(
            conn_,
            out.data(),
            input.c_str(),
            input.size());

        if (mysql_errno(conn_) != 0)
        {
            throw_error("mysql_real_escape_string() failed", input);
        }

        out.resize(len);
        return out;
    }

    /**
     * @brief Prepare a SQL statement containing `?` placeholders.
     * @param sql SQL text to prepare.
     */
    mysql_statement prepare(const std::string &sql)
    {
        ensure_open();
        return mysql_statement(conn_, sql);
    }

    /**
     * @brief Create a batch helper for multi-row insert/update statements.
     * @param prefix SQL prefix such as `INSERT INTO ... VALUES `.
     * @param max_rows Maximum number of buffered rows before flushing.
     * @param max_bytes Approximate byte threshold before flushing.
     */
    mysql_batch create_batch(const std::string &prefix,
                             std::size_t max_rows = 1000,
                             std::size_t max_bytes = 1 << 20)
    {
        return { *this, prefix, max_rows, max_bytes };
    }

    /** @brief Begin a transaction on the current connection. */
    mysql_transaction begin_transaction()
    {
        ensure_open();
        return mysql_transaction(conn_);
    }

    /** @brief Expose the raw MySQL connection handle. */
    MYSQL *native() { return conn_; }

    /** @brief Expose the raw MySQL connection handle. */
    [[nodiscard]] const MYSQL *native() const { return conn_; }

private:
    MYSQL *conn_{nullptr};

    void query_raw(const std::string &sql)
    {
        ensure_open();
        if (mysql_query(conn_, sql.c_str()) != 0)
        {
            throw_error("mysql_query() failed", sql);
        }
    }

    void ensure_open() const
    {
        if (!conn_)
        {
            throw std::logic_error("MySQL connection is closed");
        }
    }

    void cleanup()
    {
        if (conn_)
        {
            mysql_close(conn_);
            conn_ = nullptr;
        }
    }

    [[noreturn]] void throw_error(const std::string &prefix,
                                  const std::string &sql = {}) const
    {
        throw mysql_exception::from_connection(prefix, conn_, sql);
    }
};
