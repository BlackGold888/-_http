#pragma once

#include <string>

#include "auth_service.hpp"

struct HttpResult {
    int         status_code = 500;
    std::string json_body;
};

class AuthHandler {
public:
    explicit AuthHandler(AuthService& service);

    HttpResult handle_register(const std::string& body);

private:
    AuthService& service_;
};
