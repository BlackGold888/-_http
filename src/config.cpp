#include "config.hpp"

#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

std::string env_or(const char* name, const std::string& fallback) {
    const char* value = std::getenv(name);
    if (value == nullptr || *value == '\0') {
        return fallback;
    }
    return std::string(value);
}

std::uint16_t env_port(const char* name, std::uint16_t fallback) {
    const char* value = std::getenv(name);
    if (value == nullptr || *value == '\0') {
        return fallback;
    }
    int parsed = std::stoi(std::string(value));
    if (parsed < 1 || parsed > 65535) {
        throw std::runtime_error(std::string(name) + " is out of range (1-65535)");
    }
    return static_cast<std::uint16_t>(parsed);
}

std::string quote_conn_value(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 2);
    out.push_back('\'');
    for (char c : value) {
        if (c == '\\' || c == '\'') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

}

std::string Config::connection_string() const {
    std::ostringstream oss;
    oss << "host=" << quote_conn_value(db_host)
        << " port=" << db_port
        << " dbname=" << quote_conn_value(db_name)
        << " user=" << quote_conn_value(db_user)
        << " password=" << quote_conn_value(db_password)
        << " connect_timeout=5"
        << " application_name=auth_register_service";
    return oss.str();
}

Config Config::from_environment() {
    Config cfg;
    cfg.db_host     = env_or("DB_HOST", cfg.db_host);
    cfg.db_port     = env_port("DB_PORT", cfg.db_port);
    cfg.db_name     = env_or("DB_NAME", cfg.db_name);
    cfg.db_user     = env_or("DB_USER", cfg.db_user);
    cfg.db_password = env_or("DB_PASSWORD", cfg.db_password);
    cfg.server_port = env_port("SERVER_PORT", cfg.server_port);
    return cfg;
}
