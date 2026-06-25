#pragma once

#include <optional>
#include <string>

namespace roles {
inline constexpr const char* kIndividual       = "individual";
inline constexpr const char* kLogisticsPartner = "logistics_partner";
inline constexpr const char* kBusinessAccount  = "business_account";
}

struct RegisterRequest {
    std::string                username;
    std::string                email;
    std::string                phone;
    std::string                password;
    std::string                role = roles::kIndividual;
    std::optional<std::string> company_name;
    std::optional<std::string> inn;
    std::optional<std::string> metadata;
};

struct UserView {
    std::string id;
    std::string username;
    std::string email;
    std::string role;
};
