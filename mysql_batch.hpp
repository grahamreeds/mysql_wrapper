#pragma once

#include <format>
#include <string>
#include <utility>
#include <vector>

class mysql;

/**
 * @brief Helper that accumulates multi-row `VALUES (...)` fragments.
 *
 * Rows are buffered until they exceed the configured row count or size
 * limit, at which point the batch is flushed automatically.
 */
class mysql_batch
{
public:
    /**
     * @brief Construct a batch builder for a specific SQL prefix.
     * @param db Connection wrapper used to execute the batch.
     * @param prefix SQL prefix such as `INSERT INTO ... VALUES `.
     * @param max_rows Maximum number of rows to buffer before flushing.
     * @param max_bytes Approximate byte threshold before flushing.
     */
    mysql_batch(mysql &db,
          std::string prefix,
          std::size_t max_rows = 1000,
          std::size_t max_bytes = 1 << 20)
        : db_(db),
          prefix_(std::move(prefix)),
          max_rows_(max_rows),
          max_bytes_(max_bytes),
          current_bytes_(prefix_.size())
    {
    }

    mysql_batch(const mysql_batch &) = delete;
    mysql_batch &operator=(const mysql_batch &) = delete;

    mysql_batch(mysql_batch &&) = default;
    mysql_batch &operator=(mysql_batch &&) = default;

    /**
     * @brief Add one row fragment to the batch.
     * @param fmt `std::format` row template, for example `({},{})`.
     * @param args Values used to populate the row template.
     * @return Reference to this batch for fluent chaining.
     */
    template <typename... Args>
    mysql_batch &add_row(std::format_string<Args...> fmt, Args &&...args)
    {
        std::string row = std::format(fmt, std::forward<Args>(args)...);

        if (!rows_.empty() &&
            (rows_.size() >= max_rows_ ||
             current_bytes_ + row.size() + 1 > max_bytes_))
        {
            flush();
        }

        current_bytes_ += row.size();
        if (!rows_.empty())
        {
            current_bytes_ += 1;
        }

        rows_.push_back(std::move(row));
        return *this;
    }

    /** @brief Flush any buffered rows to the database immediately. */
    void flush();

    /** @brief Return the number of rows currently buffered. */
    [[nodiscard]] std::size_t size() const;

    /** @brief Return true when no rows are currently buffered. */
    [[nodiscard]] bool empty() const;

private:
    mysql &db_;
    std::string prefix_;
    std::size_t max_rows_;
    std::size_t max_bytes_;
    std::size_t current_bytes_;
    std::vector<std::string> rows_;
};
