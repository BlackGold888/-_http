#include "validation.hpp"

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>

namespace {

using nlohmann::json;

const std::regex kEmailRegex(
    R"(^[A-Za-z0-9._%+\-]+@[A-Za-z0-9.\-]+\.[A-Za-z]{2,}$)");

constexpr std::size_t kMetadataMaxBytes = 4 * 1024;

bool is_allowed_role(const std::string& role) {
    return role == roles::kIndividual ||
           role == roles::kLogisticsPartner ||
           role == roles::kBusinessAccount;
}

bool has_value(const json& j, const char* key) {
    auto it = j.find(key);
    return it != j.end() && !it->is_null();
}

bool password_meets_policy(const std::string& pw) {
    bool upper = false, lower = false, digit = false;
    for (unsigned char c : pw) {
        if (std::isupper(c)) upper = true;
        else if (std::islower(c)) lower = true;
        else if (std::isdigit(c)) digit = true;
    }
    return upper && lower && digit;
}

bool is_all_digits(const std::string& s) {
    return !s.empty() &&
           std::all_of(s.begin(), s.end(),
                       [](unsigned char c) { return std::isdigit(c) != 0; });
}

}

ValidationResult validate_register_request(const json& body) {
    ValidationResult result;

    if (!body.is_object()) {
        result.status = ValidationStatus::ValidationError;
        result.errors.push_back("request body must be a JSON object");
        return result;
    }

    RegisterRequest req;

    if (has_value(body, "role")) {
        const json& role = body.at("role");
        if (!role.is_string()) {
            result.status = ValidationStatus::ValidationError;
            result.errors.push_back("role must be a string");
            return result;
        }
        req.role = role.get<std::string>();
        if (!is_allowed_role(req.role)) {
            result.status = ValidationStatus::RoleForbidden;
            result.errors.push_back("role '" + req.role + "' is not allowed");
            return result;
        }
    }

    std::vector<std::string>& errors = result.errors;

    if (!has_value(body, "username")) {
        errors.push_back("username is required");
    } else if (!body.at("username").is_string()) {
        errors.push_back("username must be a string");
    } else {
        req.username = body.at("username").get<std::string>();
        if (req.username.empty() || req.username.size() > 64) {
            errors.push_back("username must be 1-64 characters");
        }
    }

    if (!has_value(body, "email")) {
        errors.push_back("email is required");
    } else if (!body.at("email").is_string()) {
        errors.push_back("email must be a string");
    } else {
        req.email = body.at("email").get<std::string>();
        if (req.email.size() > 255) {
            errors.push_back("email must be at most 255 characters");
        } else if (!std::regex_match(req.email, kEmailRegex)) {
            errors.push_back("email is not a valid email address");
        }
    }

    if (!has_value(body, "phone")) {
        errors.push_back("phone is required");
    } else if (!body.at("phone").is_string()) {
        errors.push_back("phone must be a string");
    } else {
        req.phone = body.at("phone").get<std::string>();
        if (req.phone.size() > 32) {
            errors.push_back("phone must be at most 32 characters");
        }
    }

    if (!has_value(body, "password")) {
        errors.push_back("password is required");
    } else if (!body.at("password").is_string()) {
        errors.push_back("password must be a string");
    } else {
        req.password = body.at("password").get<std::string>();
        if (req.password.size() < 8 || req.password.size() > 20) {
            errors.push_back("password must be 8-20 characters");
        } else if (!password_meets_policy(req.password)) {
            errors.push_back(
                "password must contain at least one uppercase letter, "
                "one lowercase letter and one digit");
        }
    }

    const bool is_business = (req.role == roles::kBusinessAccount);
    if (has_value(body, "company_name")) {
        if (!body.at("company_name").is_string()) {
            errors.push_back("company_name must be a string");
        } else {
            std::string company = body.at("company_name").get<std::string>();
            if (company.size() > 256) {
                errors.push_back("company_name must be at most 256 characters");
            } else if (is_business && company.empty()) {
                errors.push_back("company_name is required for business_account");
            } else {
                req.company_name = std::move(company);
            }
        }
    } else if (is_business) {
        errors.push_back("company_name is required for business_account");
    }

    if (has_value(body, "inn")) {
        if (!body.at("inn").is_string()) {
            errors.push_back("inn must be a string");
        } else {
            std::string inn = body.at("inn").get<std::string>();
            if (!is_all_digits(inn) || (inn.size() != 10 && inn.size() != 12)) {
                errors.push_back("inn must contain exactly 10 or 12 digits");
            } else {
                req.inn = std::move(inn);
            }
        }
    }

    if (has_value(body, "metadata")) {
        const json& meta = body.at("metadata");
        if (!meta.is_object()) {
            errors.push_back("metadata must be a JSON object");
        } else {
            std::string dumped = meta.dump();
            if (dumped.size() > kMetadataMaxBytes) {
                errors.push_back("metadata must not exceed 4KB");
            } else {
                req.metadata = std::move(dumped);
            }
        }
    }

    if (!errors.empty()) {
        result.status = ValidationStatus::ValidationError;
        return result;
    }

    result.status  = ValidationStatus::Ok;
    result.request = std::move(req);
    return result;
}
