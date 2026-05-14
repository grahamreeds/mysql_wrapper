#include "mysql_batch.hpp"
#include "mysql.hpp"

void mysql_batch::flush()
{
    if (rows_.empty())
    {
        return;
    }

    std::string sql = prefix_;
    for (std::size_t i = 0; i < rows_.size(); ++i)
    {
        if (i != 0)
        {
            sql += ",";
        }
        sql += rows_[i];
    }

    db_.query(sql);

    rows_.clear();
    current_bytes_ = prefix_.size();
}

std::size_t mysql_batch::size() const
{
    return rows_.size();
}

bool mysql_batch::empty() const
{
    return rows_.empty();
}