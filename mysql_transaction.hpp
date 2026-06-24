#pragma once

#include <mariadb/mysql.h>
#include <stdexcept>
#include <string>
#include "mysql_exception.hpp"

/**
 * @brief RAII transaction wrapper for a MySQL connection.
 *
 * Disables autocommit on construction, commits or rolls back explicitly, and
 * rolls back automatically if the transaction is still active on destruction.
 */
class mysql_transaction
{
public:
    /**
     * @brief Begin a transaction on an open connection.
     * @param conn Connection handle that owns the transaction.
     */
    explicit mysql_transaction(MYSQL *conn) : conn_(conn)
    {
        if (mysql_autocommit(conn_, 0) != 0)
        {
            throw_error("mysql_autocommit(false) failed");
        }
        active_ = true;
    }

    /** @brief Roll back any active transaction and restore autocommit. */
    ~mysql_transaction()
    {
        if (active_)
        {
            rollback_noexcept();
            restore_autocommit_noexcept();
            active_ = false;
        }
    }

    mysql_transaction(const mysql_transaction &) = delete;
    mysql_transaction &operator=(const mysql_transaction &) = delete;

    /** @brief Move a transaction object without duplicating transaction state. */
    mysql_transaction(mysql_transaction &&other) noexcept : conn_(other.conn_), active_(other.active_)
    {
        other.active_ = false;
    }

    /** @brief Move-assign a transaction object. */
    mysql_transaction &operator=(mysql_transaction &&other) noexcept
    {
        if (this != &other)
        {
            if (active_)
            {
                rollback_noexcept();
                restore_autocommit_noexcept();
            }
            conn_ = other.conn_;
            active_ = other.active_;
            other.active_ = false;
        }
        return *this;
    }

    /** @brief Commit the transaction and restore autocommit mode. */
    void commit()
    {
        ensure_active();

        if (mysql_commit(conn_) != 0)
        {
            throw_error("mysql_commit() failed");
        }
        finish();
    }

    /** @brief Roll back the transaction and restore autocommit mode. */
    void rollback()
    {
        ensure_active();

        if (mysql_rollback(conn_) != 0)
        {
            throw_error("mysql_rollback() failed");
        }
        finish();
    }

    /** @brief Return true when the transaction is still active. */
    [[nodiscard]] bool active() const
    {
        return active_;
    }

private:
    MYSQL *conn_{nullptr};
    bool active_{false};

    void ensure_active() const
    {
        if (!active_)
        {
            throw std::logic_error("Transaction is no longer active");
        }
    }

    void finish()
    {
        if (mysql_autocommit(conn_, 1) != 0)
        {
            throw_error("mysql_autocommit(true) failed");
        }
        active_ = false;
    }

    [[noreturn]] void throw_error(const std::string &prefix) const
    {
        throw mysql_exception::from_connection(prefix, conn_);
    }

    void rollback_noexcept() noexcept
    {
        if (conn_)
        {
            (void)mysql_rollback(conn_);
        }
    }

    void restore_autocommit_noexcept() noexcept
    {
        if (conn_)
        {
            (void)mysql_autocommit(conn_, 1);
        }
    }
};
