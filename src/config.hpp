#pragma once

#include <cstdint>
#include <string>

struct Config {
    std::string   db_host     = "localhost";
    std::uint16_t db_port     = 5432;
    std::string   db_name     = "authdb";
    std::string   db_user     = "authuser";
    std::string   db_password = "authpass";
    std::uint16_t server_port = 8080;

    unsigned    worker_threads = 0;
    std::size_t db_pool_size   = 8;

    std::string connection_string() const;

    static Config from_environment();
};
