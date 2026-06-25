#pragma once

#include <optional>
#include "db_pool.hpp"
#include "models.hpp"

enum class RegisterStatus {
    Created,
    AlreadyExistsIdempotent,
    Conflict,
    InternalError
};

struct RegisterOutcome {
    RegisterStatus          status = RegisterStatus::InternalError;
    std::optional<UserView> user;
};

class AuthService {
public:
    explicit AuthService(ConnectionPool& pool);

    RegisterOutcome register_user(const RegisterRequest& req);

private:
    RegisterOutcome resolve_existing(pqxx::connection& conn,
                                     const RegisterRequest& req);

    ConnectionPool& pool_;
};
