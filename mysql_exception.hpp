#pragma once

#include <mariadb/mysql.h>
#include <stdexcept>
#include <string>

/**
 * @brief Exception type used by the MySQL wrapper.
 *
 * Captures the failing operation, the MySQL error number, SQLSTATE, the
 * server-provided error text, and optionally the SQL statement involved.
 */
class mysql_exception : public std::runtime_error
{
public:
    /**
     * @brief Construct a MySQL exception with explicit error details.
     * @param operation Human-readable operation name.
     * @param error_code MySQL error number.
     * @param sql_state MySQL SQLSTATE string.
     * @param error_text Server-provided error message.
     * @param sql Optional SQL text associated with the failure.
     */
    mysql_exception(std::string operation,
                    unsigned int error_code,
                    std::string sql_state,
                    std::string error_text,
                    std::string sql = {})
        : std::runtime_error(build_message(operation, error_code, sql_state, error_text, sql)),
          operation_(std::move(operation)),
          error_code_(error_code),
          sql_state_(std::move(sql_state)),
          error_text_(std::move(error_text)),
          sql_(std::move(sql))
    {
    }

    /** @brief Return the wrapper operation that failed. */
    [[nodiscard]] const std::string &operation() const noexcept
    {
        return operation_;
    }

    /** @brief Return the numeric MySQL error code. */
    [[nodiscard]] unsigned int error_code() const noexcept
    {
        return error_code_;
    }

    /** @brief Return the MySQL SQLSTATE value. */
    [[nodiscard]] const std::string &sql_state() const noexcept
    {
        return sql_state_;
    }

    /** @brief Return the server-provided error text. */
    [[nodiscard]] const std::string &error_text() const noexcept
    {
        return error_text_;
    }

    /** @brief Return the SQL text associated with the failure, if any. */
    [[nodiscard]] const std::string &sql() const noexcept
    {
        return sql_;
    }

    /**
     * @brief Build an exception from a MYSQL connection handle.
     * @param operation Human-readable operation name.
     * @param conn Connection handle that reported the error.
     * @param sql Optional SQL text associated with the failure.
     */
    static mysql_exception from_connection(const std::string &operation,
                                           MYSQL *conn,
                                           const std::string &sql = {})
    {
        return
        {
            operation,
            conn ? mysql_errno(conn) : 0,
            conn ? mysql_sqlstate(conn) : "HY000",
            conn ? mysql_error(conn) : "MySQL connection is null",
            sql
        };
    }

    /**
     * @brief Build an exception from a prepared statement handle.
     * @param operation Human-readable operation name.
     * @param stmt Statement handle that reported the error.
     * @param sql Optional SQL text associated with the failure.
     */
    static mysql_exception from_statement(const std::string &operation,
                                          MYSQL_STMT *stmt,
                                          const std::string &sql = {})
    {
        return
        {
            operation,
            stmt ? mysql_stmt_errno(stmt) : 0,
            stmt ? mysql_stmt_sqlstate(stmt) : "HY000",
            stmt ? mysql_stmt_error(stmt) : "MySQL statement is null",
            sql
        };
    }

private:
    std::string operation_;
    unsigned int error_code_;
    std::string sql_state_;
    std::string error_text_;
    std::string sql_;

    static std::string build_message(const std::string &operation,
                                     unsigned int error_code,
                                     const std::string &sql_state,
                                     const std::string &error_text,
                                     const std::string &sql)
    {
        std::string message = operation +
                              " [errno=" + std::to_string(error_code) +
                              ", sqlstate=" + sql_state + "]: " + error_text;

        if (!sql.empty())
        {
            message += " | SQL: " + sql;
        }

        return message;
    }
};
