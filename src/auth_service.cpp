#include "auth_service.hpp"

#include <nlohmann/json.hpp>
#include <pqxx/pqxx>
#include <spdlog/spdlog.h>

#include <exception>
#include <optional>
#include <string>

#include "password.hpp"

namespace {

using nlohmann::json;

UserView row_to_user(const pqxx::row& row) {
    return UserView{
        row["id"].as<std::string>(),
        row["username"].as<std::string>(),
        row["email"].as<std::string>(),
        row["role"].as<std::string>(),
    };
}

bool field_eq(const pqxx::field& f, const std::optional<std::string>& v) {
    if (f.is_null()) {
        return !v.has_value();
    }
    if (!v.has_value()) {
        return false;
    }
    return f.as<std::string>() == *v;
}

bool metadata_eq(const pqxx::field& f, const std::optional<std::string>& req_meta) {
    json stored = f.is_null()
                      ? json(nullptr)
                      : json::parse(f.as<std::string>(), nullptr, false);
    json incoming = req_meta.has_value()
                        ? json::parse(*req_meta, nullptr, false)
                        : json(nullptr);
    return stored == incoming;
}

bool same_registration(const pqxx::row& row, const RegisterRequest& req) {
    if (row["phone"].as<std::string>() != req.phone) return false;
    if (row["role"].as<std::string>() != req.role) return false;
    if (!field_eq(row["company_name"], req.company_name)) return false;
    if (!field_eq(row["inn"], req.inn)) return false;
    if (!metadata_eq(row["metadata"], req.metadata)) return false;
    return password::verify(row["password_hash"].as<std::string>(), req.password);
}

}

AuthService::AuthService(ConnectionPool& pool) : pool_(pool) {}

RegisterOutcome AuthService::register_user(const RegisterRequest& req) {
    std::string password_hash;
    try {
        password_hash = password::hash(req.password);
    } catch (const std::exception& e) {
        spdlog::error("password hashing failed: {}", e.what());
        return {RegisterStatus::InternalError, std::nullopt};
    }

    constexpr int kMaxAttempts = 2;
    for (int attempt = 1;; ++attempt) {
        try {
            ConnectionPool::Lease lease = pool_.acquire();

            try {
                pqxx::work txn(*lease);
                pqxx::result r = txn.exec_params(
                    "INSERT INTO users "
                    "(username, email, phone, password_hash, role, company_name, inn, metadata) "
                    "VALUES ($1, $2, $3, $4, $5, $6, $7, $8::jsonb) "
                    "RETURNING id, username, email, role",
                    req.username, req.email, req.phone, password_hash, req.role,
                    req.company_name, req.inn, req.metadata);
                txn.commit();

                UserView user = row_to_user(r[0]);
                spdlog::info("registered new user id={} username={} role={}",
                             user.id, user.username, user.role);
                return {RegisterStatus::Created, user};
            } catch (const pqxx::unique_violation& e) {
                spdlog::debug("unique violation on insert: {}", e.what());
                return resolve_existing(*lease, req);
            }
        } catch (const pqxx::broken_connection& e) {
            if (attempt < kMaxAttempts) {
                spdlog::warn("broken DB connection, retrying (attempt {}): {}",
                             attempt, e.what());
                continue;
            }
            spdlog::error("database connection error after {} attempts: {}",
                          attempt, e.what());
            return {RegisterStatus::InternalError, std::nullopt};
        } catch (const std::exception& e) {
            spdlog::error("registration failed: {}", e.what());
            return {RegisterStatus::InternalError, std::nullopt};
        }
    }
}

RegisterOutcome AuthService::resolve_existing(pqxx::connection& conn,
                                              const RegisterRequest& req) {
    try {
        pqxx::work txn(conn);
        pqxx::result r = txn.exec_params(
            "SELECT id, username, email, phone, role, company_name, inn, "
            "password_hash, metadata "
            "FROM users WHERE username = $1 AND email = $2",
            req.username, req.email);
        txn.commit();

        if (r.empty()) {
            spdlog::info("registration conflict for username={} email={}",
                         req.username, req.email);
            return {RegisterStatus::Conflict, std::nullopt};
        }

        const pqxx::row row = r[0];
        if (same_registration(row, req)) {
            UserView user = row_to_user(row);
            spdlog::info("idempotent registration for existing user id={} username={}",
                         user.id, user.username);
            return {RegisterStatus::AlreadyExistsIdempotent, user};
        }

        spdlog::info("registration conflict: existing user differs username={}",
                     req.username);
        return {RegisterStatus::Conflict, std::nullopt};
    } catch (const pqxx::broken_connection&) {
        throw;
    } catch (const std::exception& e) {
        spdlog::error("existing-user lookup failed: {}", e.what());
        return {RegisterStatus::InternalError, std::nullopt};
    }
}
