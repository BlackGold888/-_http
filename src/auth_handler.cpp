#include "auth_handler.hpp"

#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

#include <string>
#include <vector>

#include "validation.hpp"

namespace {

using nlohmann::json;

HttpResult make_error(int status_code, const std::string& code,
                      const std::string& message,
                      const std::vector<std::string>& details = {}) {
    json body = {
        {"success", false},
        {"error", code},
        {"message", message},
    };
    if (!details.empty()) {
        body["details"] = details;
    }
    return {status_code, body.dump()};
}

HttpResult make_success(const UserView& user) {
    json body = {
        {"success", true},
        {"message", "User registered successfully."},
        {"user",
         {
             {"id", user.id},
             {"username", user.username},
             {"email", user.email},
             {"role", user.role},
         }},
    };
    return {200, body.dump()};
}

}

AuthHandler::AuthHandler(AuthService& service) : service_(service) {}

HttpResult AuthHandler::handle_register(const std::string& body) {
    json parsed = json::parse(body, nullptr, false);
    if (parsed.is_discarded()) {
        return make_error(400, "validation_error", "Request body is not valid JSON");
    }

    ValidationResult validation = validate_register_request(parsed);
    switch (validation.status) {
        case ValidationStatus::RoleForbidden:
            return make_error(403, "registration_forbidden",
                              "The requested role is not allowed",
                              validation.errors);
        case ValidationStatus::ValidationError:
            return make_error(400, "validation_error",
                              "One or more fields are invalid",
                              validation.errors);
        case ValidationStatus::Ok:
            break;
    }

    RegisterOutcome outcome = service_.register_user(validation.request);
    switch (outcome.status) {
        case RegisterStatus::Created:
        case RegisterStatus::AlreadyExistsIdempotent:
            return make_success(*outcome.user);
        case RegisterStatus::Conflict:
            return make_error(400, "registration_failed",
                              "A user with this username or email already exists");
        case RegisterStatus::InternalError:
        default:
            return make_error(500, "internal_error", "Internal server error");
    }
}
