#include <spdlog/spdlog.h>

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <thread>

#include "auth_handler.hpp"
#include "auth_service.hpp"
#include "config.hpp"
#include "db_pool.hpp"
#include "http_server.hpp"
#include "logger.hpp"
#include "password.hpp"

int main() {
    init_logging();

    try {
        password::init();

        Config config = Config::from_environment();

        unsigned threads = std::max(2u, std::thread::hardware_concurrency());
        std::size_t pool_size = std::max<std::size_t>(threads, config.db_pool_size);

        spdlog::info("starting auth_register_service");
        spdlog::info("database: {}@{}:{}/{}", config.db_user, config.db_host,
                     config.db_port, config.db_name);

        ConnectionPool pool(config.connection_string(), pool_size);

        try {
            ConnectionPool::Lease lease = pool.acquire();
            (void)lease;
            spdlog::info("database connection OK");
        } catch (const std::exception& e) {
            spdlog::warn("database not reachable at startup: {} "
                         "(will retry on demand)", e.what());
        }

        AuthService service(pool);
        AuthHandler handler(service);

        HttpServer server(handler, "0.0.0.0", config.server_port, threads);
        server.run();

        return 0;
    } catch (const std::exception& e) {
        spdlog::critical("fatal: {}", e.what());
        return 1;
    }
}
