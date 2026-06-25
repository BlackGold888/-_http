#include "db_pool.hpp"

#include <stdexcept>
#include <utility>

ConnectionPool::ConnectionPool(std::string conn_str, std::size_t size)
    : conn_str_(std::move(conn_str)),
      available_(size == 0 ? 1 : size) {}

std::unique_ptr<pqxx::connection> ConnectionPool::make_connection() const {
    return std::make_unique<pqxx::connection>(conn_str_);
}

ConnectionPool::Lease ConnectionPool::acquire() {
    std::unique_ptr<pqxx::connection> conn;

    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return available_ > 0; });
        --available_;
        if (!idle_.empty()) {
            conn = std::move(idle_.front());
            idle_.pop();
        }
    }

    try {
        if (!conn || !conn->is_open()) {
            conn = make_connection();
        }
    } catch (...) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++available_;
        }
        cv_.notify_one();
        throw;
    }

    return Lease(*this, std::move(conn));
}

void ConnectionPool::release(std::unique_ptr<pqxx::connection> conn) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (conn && conn->is_open()) {
            idle_.push(std::move(conn));
        }
        ++available_;
    }
    cv_.notify_one();
}

ConnectionPool::Lease::Lease(ConnectionPool& pool,
                             std::unique_ptr<pqxx::connection> conn)
    : pool_(&pool), conn_(std::move(conn)) {}

ConnectionPool::Lease::~Lease() {
    if (conn_) {
        pool_->release(std::move(conn_));
    }
}
