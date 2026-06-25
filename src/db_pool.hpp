#pragma once

#include <pqxx/pqxx>

#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <queue>
#include <string>

class ConnectionPool {
public:
    ConnectionPool(std::string conn_str, std::size_t size);

    class Lease {
    public:
        Lease(ConnectionPool& pool, std::unique_ptr<pqxx::connection> conn);
        ~Lease();

        Lease(const Lease&)            = delete;
        Lease& operator=(const Lease&) = delete;
        Lease(Lease&&)                 = default;
        Lease& operator=(Lease&&)      = delete;

        pqxx::connection& operator*()  const { return *conn_; }
        pqxx::connection* operator->() const { return conn_.get(); }

    private:
        ConnectionPool*                   pool_;
        std::unique_ptr<pqxx::connection> conn_;
    };

    Lease acquire();

private:
    std::unique_ptr<pqxx::connection> make_connection() const;
    void release(std::unique_ptr<pqxx::connection> conn);

    const std::string                             conn_str_;
    std::mutex                                    mutex_;
    std::condition_variable                       cv_;
    std::queue<std::unique_ptr<pqxx::connection>> idle_;
    std::size_t                                   available_;
};
